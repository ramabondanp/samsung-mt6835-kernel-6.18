// SPDX-License-Identifier: GPL-2.0
/*
 * MediaTek UART APDMA driver.
 *
 * Copyright (c) 2019 MediaTek Inc.
 * Author: Long Cheng <long.cheng@mediatek.com>
 */

#include <linux/clk.h>
#include <linux/clk-provider.h>
#include <linux/dmaengine.h>
#include <linux/dma-mapping.h>
#include <linux/err.h>
#include <linux/init.h>
#include <linux/interrupt.h>
#include <linux/iopoll.h>
#include <linux/kernel.h>
#include <linux/list.h>
#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/of_dma.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/serial_8250.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/sched/clock.h>
#include "../virt-dma.h"
#include "../../tty/serial/8250/8250.h"
#include "mtk-uart-apdma-debug.h"
#include "mtk-uart-apdma.h"

static const unsigned int vff_reg_addr[VFF_REG_NUM] = {
	VFF_WPT,
	VFF_RPT,
	VFF_INT_FLAG,
	VFF_INT_EN,
	VFF_EN,
	VFF_INT_BUF_SIZE,
	VFF_DEBUG_STATUS,
	VFF_THRE,
	VFF_FLUSH,
	VFF_ADDR,
	VFF_STOP,
	VFF_VALID_SIZE,
};

static unsigned long long num;
static u32 flag_state;
static u32 g_vff_sz;
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
atomic_t tx_res_status;
atomic_t rx_res_status;
static u32 peri_0_axi_dbg;
static struct clk *g_dma_clk;
struct mutex g_dma_clk_mutex;
DEFINE_SPINLOCK(g_dma_clk_lock);
atomic_t dma_clk_count;
static u32 clk_count;
struct mtk_chan *hub_dma_tx_chan;
struct mtk_chan *hub_dma_rx_chan;
struct mtk_chan db_chan;
struct mtk_chan db_chan2;

#if !IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
#if IS_ENABLED(CONFIG_MTK_IRQ_DBG)
extern void mt_irq_dump_status(u32 irq);
#endif
#endif

#endif

static inline struct mtk_uart_apdmadev *
to_mtk_uart_apdma_dev(struct dma_device *d)
{
	return container_of(d, struct mtk_uart_apdmadev, ddev);
}

static inline struct mtk_chan *to_mtk_uart_apdma_chan(struct dma_chan *c)
{
	return container_of(c, struct mtk_chan, vc.chan);
}

static inline struct mtk_uart_apdma_desc *to_mtk_uart_apdma_desc
	(struct dma_async_tx_descriptor *t)
{
	return container_of(t, struct mtk_uart_apdma_desc, vd.tx);
}

static void mtk_uart_apdma_write(struct mtk_chan *c,
			       u32 reg, u32 val)
{
	writel(val, c->base + reg);
	/* Flush register write */
	mb();
}

static u32 mtk_uart_apdma_read(struct mtk_chan *c, u32 reg)
{
	return readl(c->base + reg);
}

static void mtk_uart_apdma_set_fail_info(struct mtk_chan *c , unsigned long err)
{
	if (!c)
		return;

	if (err && err < DMA_DEBUG_INFO_MAX) {
		c->chan_debug_value |= 1 << err;
		if (c->dir == DMA_MEM_TO_DEV)
			set_bit(err, &c->dma_tx_err);
		else
			set_bit(err, &c->dma_rx_err);
	} else
		c->chan_debug_value = DMA_DEFAULT_VALUE;
}

static void mtk_uart_apdma_desc_free(struct virt_dma_desc *vd)
{
	unsigned long flags;
	struct mtk_uart_apdma_desc *d = NULL;
	struct mtk_chan *c = NULL;
	struct virt_dma_chan *vc = to_virt_chan(vd->tx.chan);

	c = container_of(vc, struct mtk_chan, vc);
	d = container_of(vd, struct mtk_uart_apdma_desc, vd);
	spin_lock_irqsave(&c->dma_lock, flags);
	c->chan_desc_count--;
	spin_unlock_irqrestore(&c->dma_lock, flags);
	if (d->is_global_vd)
		d->is_using = false;
	else
		kfree(d);
}

void mtk_save_uart_apdma_reg(struct dma_chan *chan, u32 *reg_buf)
{
	struct mtk_chan *c = NULL;

	if (!chan || !reg_buf)
		return;

	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return;

	reg_buf[0] = mtk_uart_apdma_read(c, VFF_INT_FLAG);
	reg_buf[1] = mtk_uart_apdma_read(c, VFF_INT_EN);
	reg_buf[2] = mtk_uart_apdma_read(c, VFF_EN);
	reg_buf[3] = mtk_uart_apdma_read(c, VFF_FLUSH);
	reg_buf[4] = mtk_uart_apdma_read(c, VFF_ADDR);
	reg_buf[5] = mtk_uart_apdma_read(c, VFF_LEN);
	reg_buf[6] = mtk_uart_apdma_read(c, VFF_THRE);
	reg_buf[7] = mtk_uart_apdma_read(c, VFF_WPT);
	reg_buf[8] = mtk_uart_apdma_read(c, VFF_RPT);
	reg_buf[9] = mtk_uart_apdma_read(c, VFF_INT_BUF_SIZE);
	reg_buf[10] = mtk_uart_apdma_read(c, VFF_VALID_SIZE);
	reg_buf[11] = mtk_uart_apdma_read(c, VFF_LEFT_SIZE);
	reg_buf[12] = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	reg_buf[13] = mtk_uart_apdma_read(c, VFF_4G_SUPPORT);
}
EXPORT_SYMBOL(mtk_save_uart_apdma_reg);

static void mtk_print_apdma_reg(const char *str, u32 *dma_reg_buf)
{
	if (!str || !dma_reg_buf) {
		pr_info("[%s]: str or dma_reg_bug is NULL\n", __func__);
		return;
	}

	pr_info("[%s][%s]int_flag=0x%x int_en=0x%x en=0x%x flush=0x%x "
		"addr=0x%x len=0x%x thre=0x%x wpt=0x%x rpt=0x%x "
		"int_buf_size=0x%x valid_size=0x%x left_size=0x%x debug_sta=0x%x\n",
		__func__,str,dma_reg_buf[0],dma_reg_buf[1],dma_reg_buf[2],dma_reg_buf[3],
		dma_reg_buf[4],dma_reg_buf[5],dma_reg_buf[6],dma_reg_buf[7],dma_reg_buf[8],
		dma_reg_buf[9],dma_reg_buf[10],dma_reg_buf[11],dma_reg_buf[12]);
}

void mtk_uart_apdma_start_record(struct dma_chan *chan)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);

	c->start_record_wpt =  mtk_uart_apdma_read(c, VFF_WPT);
	c->start_record_rpt = mtk_uart_apdma_read(c, VFF_RPT);
	c->start_int_flag =  mtk_uart_apdma_read(c, VFF_INT_FLAG);
	c->start_int_en =  mtk_uart_apdma_read(c, VFF_INT_EN);
	c->start_en =  mtk_uart_apdma_read(c, VFF_EN);
	c->start_int_buf_size =  mtk_uart_apdma_read(c, VFF_INT_BUF_SIZE);
	c->start_record_time = sched_clock();
	c->start_debug_states = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	c->start_vff_thre = mtk_uart_apdma_read(c, VFF_THRE);
	c->start_flush = mtk_uart_apdma_read(c, VFF_FLUSH);
	c->start_addr = mtk_uart_apdma_read(c, VFF_ADDR);
	c->start_stop = mtk_uart_apdma_read(c, VFF_STOP);
	c->start_valid_size = mtk_uart_apdma_read(c, VFF_VALID_SIZE);
}
EXPORT_SYMBOL(mtk_uart_apdma_start_record);

int mtk_uart_apdma_is_parse_dbg(struct dma_chan *chan)
{
	struct mtk_chan *c = NULL;

	if (!chan)
		return 0;
	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return 0;

	return atomic_read(&c->is_parse_dbg);
}
EXPORT_SYMBOL(mtk_uart_apdma_is_parse_dbg);

unsigned long mtk_uart_apdma_get_trx_err_sta(struct dma_chan *chan, u32 dir)
{
	struct mtk_chan *c = NULL;

	if (!chan)
		return 0;
	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return 0;

	if (dir == DMA_MEM_TO_DEV)
		return c->dma_tx_err;
	else
		return c->dma_rx_err;
}
EXPORT_SYMBOL(mtk_uart_apdma_get_trx_err_sta);

static u32 mtk_uart_apdma_cal_point_diff(u32 old_p, u32 new_p, struct dma_chan *chan)
{
	u32 diff = 0, len = 0;
	struct mtk_chan *c = NULL;

	if (!chan)
		return 0;
	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return 0;

	len = c->cfg.src_port_window_size;
	diff = (new_p & VFF_RING_SIZE) - (old_p & VFF_RING_SIZE);

	if ((new_p ^ old_p) & VFF_RING_WRAP)
		diff += len;

	return diff;
}

void mtk_uart_apdma_init_dbg_sta(struct dma_chan *chan, u32 en, u32 tmo_cnt, u32 tmo)
{
	struct mtk_chan *c = NULL;
	u32 i;

	if (!chan)
		return;

	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return;
	if (en == 0) {
		pr_debug("[%s]-[0x%x] Don't support log auto parse\n", __func__,
			c->is_hub_port);
		return;
	}
	c->dma_log_parse_en = en;
	c->tmo_cnt = tmo_cnt;
	c->tmo = tmo;
	c->rec_cnt = 0;
	atomic_set(&c->is_parse_dbg, 0);

	memset(c->dma_dbg_info, 0, sizeof(c->dma_dbg_info));
	for (i = 0; i < DMA_IRQ_ERR_MAX; i++) {
		c->irq_item[i].val = IRQ_NORMAL;
		c->irq_item[i].ts = 0;
		c->irq_item[i].last_pending = false;
		c->irq_item[i].cnt = 0;
	}

	if (c->dir == DMA_MEM_TO_DEV)
		c->dma_tx_err = 0;
	else
		c->dma_rx_err = 0;

}
EXPORT_SYMBOL(mtk_uart_apdma_init_dbg_sta);

/*
 * Determine the dma reg that does not meet the expectations and
 * set it to the corresponding ctrl bit.
 */
u32 *mtk_uart_apdma_get_ctrl_bits(struct dma_chan *chan, unsigned long *ctrl)
{
	struct mtk_chan *c = NULL;

	if (!chan || !ctrl)
		return NULL;

	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return NULL;

	*ctrl = 0;

	if (c->dma_dbg_info[VFF_INT_BUF_SIZE_IDX])
		set_bit(VFF_INT_BUF_SIZE_IDX, ctrl);
	if (c->dma_dbg_info[VFF_FLUSH_IDX])
		set_bit(VFF_FLUSH_IDX, ctrl);
	if (c->dma_dbg_info[VFF_STOP_IDX])
		set_bit(VFF_STOP_IDX, ctrl);
	if (c->dma_dbg_info[VFF_WPT_IDX] != c->dma_dbg_info[VFF_RPT_IDX]) {
		set_bit(VFF_WPT_IDX, ctrl);
		set_bit(VFF_RPT_IDX, ctrl);
	}
	if (!c->dma_dbg_info[VFF_EN_IDX])
		set_bit(VFF_EN_IDX, ctrl);

	if (*ctrl)
		set_bit(VFF_DEBUG_STATUS_IDX, ctrl);

	return c->dma_dbg_info;
}
EXPORT_SYMBOL(mtk_uart_apdma_get_ctrl_bits);

/* Parse APMDA error type. */
static void mtk_uart_apdma_debug_parse(struct dma_chan *chan, u32 *vff_regs)
{
	u32 cnt1, cnt2;
	struct mtk_chan *c = NULL;

	if (!chan || !vff_regs) {
		pr_info("[%s] para is NULL\n", __func__);
		return;
	}
	c = to_mtk_uart_apdma_chan(chan);
	if (!c) {
		pr_info("[%s] para is NULL\n", __func__);
		return;
	}

	memcpy(c->dma_dbg_info, vff_regs, sizeof(u32) * VFF_REG_NUM);
	cnt1 = mtk_uart_apdma_cal_point_diff(c->start_record_wpt, vff_regs[VFF_WPT_IDX], chan);
	cnt2 = mtk_uart_apdma_cal_point_diff(c->start_record_rpt, vff_regs[VFF_RPT_IDX], chan);

	if (c->dir == DMA_MEM_TO_DEV) {
		if ((vff_regs[VFF_WPT_IDX] != vff_regs[VFF_RPT_IDX]) || (cnt1 != cnt2))
			set_bit(DMA_TXERR_TO, &c->dma_tx_err);
		else if (c->irq_item[DMA_IRQ].val == IRQ_ABNORMAL)
			set_bit(DMA_TXERR_IRQ_PENDING, &c->dma_tx_err);
		else if (c->irq_item[DMA_IRQ_THD].val == IRQ_ABNORMAL)
			set_bit(DMA_TXERR_THD_PENDING, &c->dma_tx_err);
	} else {
		if (cnt1 != cnt2) {
			if (c->irq_item[DMA_IRQ].val == IRQ_ABNORMAL)
				set_bit(DMA_RXERR_IRQ_PENDING, &c->dma_rx_err);
			else if (c->irq_item[DMA_IRQ_THD].val == IRQ_ABNORMAL)
				set_bit(DMA_RXERR_THD_PENDING, &c->dma_rx_err);
			else if (c->irq_item[DMA_IRQ_ERR].val == IRQ_ABNORMAL)
				set_bit(DMA_RXERR_IRQ_ERR, &c->dma_rx_err);
		} else if (cnt1 == cnt2 && cnt1 == 0)
			/* FW may not reply, but need to double check by uart status  */
			set_bit(DMA_RXERR_NOE, &c->dma_rx_err);
		else if (cnt1 == cnt2 && cnt1 != 0)
			set_bit(DMA_RXERR_WQ, &c->dma_rx_err);
	}
}

/*
 * This function updates the status,timestamp, and count of a specific IRQ type
 * for the given DMA channel, based on whether the IRQ is pending or not.
 */
static void mtk_uart_apdma_update_irq_sta(struct dma_chan *chan, enum dma_irq_type type,
			bool is_pending)
{
	struct mtk_chan *c = NULL;
	struct dma_irq_item *it = NULL;

	if (!chan)
		return;
	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return;
	if (type < 0 || type >= DMA_IRQ_ERR_MAX)
		return;
	it = &c->irq_item[type];
	if (!it)
		return;

	if (is_pending) {
		/* If the previous status was not pending and the current is pending,
		 * update the timestamp to calculate the pending duration.
		 * If the previois status was already pending, there is no need to
		 * update the timestamp.
		 */
		if (!it->last_pending)
			it->ts = sched_clock();
		it->cnt++;
	} else {
		/*
		 * If the previous status was pending and the current is not,
		 * update the timestamp to calculate the pending duration.
		 */
		if (it->last_pending)
			it->ts = sched_clock();
	}
	it->last_pending = is_pending;
}

static void mtk_uart_apdma_mark_dma_irq_err(struct dma_chan *chan)
{
	unsigned long long now_time, pend_time;
	u32 i;
	struct dma_irq_item *it = NULL;
	struct mtk_chan *c = NULL;

	if (!chan)
		return;
	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return;
	now_time = sched_clock();

	for (i = 0; i < DMA_IRQ_ERR_MAX; i++) {
		it = &c->irq_item[i];
		if (!it)
			return;
		if (it->last_pending && it->ts > 0) {
			pend_time = now_time - it->ts;
			if (pend_time >= c->tmo || it->cnt >= c->tmo_cnt)
				it->val = IRQ_ABNORMAL;
		}
	}
}

void mtk_uart_apdma_end_record(struct dma_chan *chan)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	u32 vff_regs[VFF_REG_NUM];
	u32 i;
	unsigned long long starttime = c->start_record_time;
	unsigned long long endtime = sched_clock();
	unsigned long long diff_ns = endtime - starttime;
	unsigned long ns1 = do_div(starttime, 1000000000);
	unsigned long ns2 = do_div(endtime, 1000000000);

	for (i = 0; i < VFF_REG_NUM; i++)
		vff_regs[i] = mtk_uart_apdma_read(c, vff_reg_addr[i]);

	pr_info("[%s] [%s] [0x%x] [start %5lu.%06lu] wpt=0x%x, rpt=0x%x, int_flag=0x%x, int_en=0x%x, "
		"en=0x%x, int_buf_size=0x%x, 0x%x = 0x%x\n"
		"[%s] [%s] debug_states=0x%x, vff_thre=0x%x, flush=0x%x, addr=0x%x, stop=0x%x, "
		"valid_size=0x%x\n",
		__func__, c->dir == DMA_DEV_TO_MEM ? "dma_rx" : "dma_tx",c->is_hub_port,
		(unsigned long)starttime, ns1 / 1000, c->start_record_wpt, c->start_record_rpt,
		c->start_int_flag, c->start_int_en, c->start_en, c->start_int_buf_size,
		peri_0_axi_dbg, c->peri_dbg,
		__func__, c->dir == DMA_DEV_TO_MEM ? "dma_rx" : "dma_tx",
		c->start_debug_states,c->start_vff_thre,c->start_flush,
		c->start_addr,c->start_stop,c->start_valid_size);

	pr_info("[%s] [%s] [0x%x] [end   %5lu.%06lu] wpt=0x%x, rpt=0x%x, int_flag=0x%x, int_en=0x%x, "
		"en=0x%x, int_buf_size=0x%x\n"
		"[%s] [%s] debug_states=0x%x, vff_thre=0x%x, flush=0x%x, addr=0x%x, stop=0x%x, "
		"valid_size=0x%x\n",
		__func__, c->dir == DMA_DEV_TO_MEM ? "dma_rx" : "dma_tx",c->is_hub_port,
		(unsigned long)endtime, ns2 / 1000, vff_regs[VFF_WPT_IDX], vff_regs[VFF_RPT_IDX],
		vff_regs[VFF_INT_FLAG_IDX], vff_regs[VFF_INT_EN_IDX], vff_regs[VFF_EN_IDX],
		vff_regs[VFF_INT_BUF_SIZE_IDX],
		__func__, c->dir == DMA_DEV_TO_MEM ? "dma_rx" : "dma_tx",
		vff_regs[VFF_DEBUG_STATUS_IDX], vff_regs[VFF_THRE_IDX], vff_regs[VFF_FLUSH_IDX],
		vff_regs[VFF_ADDR_IDX], vff_regs[VFF_STOP_IDX], vff_regs[VFF_VALID_SIZE_IDX]);

	if (c->dma_log_parse_en) {
		c->rec_cnt++;
		if (c->dir == DMA_MEM_TO_DEV) {
			mtk_uart_apdma_update_irq_sta(chan, DMA_IRQ,
					(CHECK_TXIRQ_IS_PENDING(vff_regs[VFF_INT_EN_IDX],
					vff_regs[VFF_INT_FLAG_IDX])));
			mtk_uart_apdma_update_irq_sta(chan, DMA_IRQ_THD,
					atomic_read(&c->txdma_state));
		} else {
			mtk_uart_apdma_update_irq_sta(chan, DMA_IRQ,
					(CHECK_RXIRQ_IS_PENDING(vff_regs[VFF_INT_EN_IDX],
					vff_regs[VFF_INT_FLAG_IDX])));
			mtk_uart_apdma_update_irq_sta(chan, DMA_IRQ_THD,
					!(vff_regs[VFF_INT_EN_IDX]));
			mtk_uart_apdma_update_irq_sta(chan, DMA_IRQ_ERR,
					(CHECK_RX_IRQ_IS_ERR(vff_regs[VFF_INT_EN_IDX],
					vff_regs[VFF_INT_FLAG_IDX],
					vff_regs[VFF_WPT_IDX] == vff_regs[VFF_RPT_IDX])));
		}

		/* More than tmo/cnt start parsing dma err */
		if (diff_ns >= c->tmo || c->rec_cnt >= c->tmo_cnt) {
			atomic_set(&c->is_parse_dbg, 1);
			mtk_uart_apdma_mark_dma_irq_err(chan);
			mtk_uart_apdma_debug_parse(chan, vff_regs);
		}
	}

#if !IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
#if IS_ENABLED(CONFIG_MTK_IRQ_DBG)
	if (CHECK_TXIRQ_IS_PENDING(vff_regs[VFF_INT_EN_IDX],
				vff_regs[VFF_INT_FLAG_IDX])
		|| CHECK_RXIRQ_IS_PENDING(vff_regs[VFF_INT_EN_IDX],
				vff_regs[VFF_INT_FLAG_IDX]))
		mt_irq_dump_status(c->irq);
#endif
#endif
}
EXPORT_SYMBOL(mtk_uart_apdma_end_record);

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
static u32 mtk_uart_apdma_get_peri_axi_status(void)
{
	void __iomem *peri_remap_0_axi_dbg = NULL;
	u32 ret = 0;

	if (peri_0_axi_dbg == 0)
		return 0;
	peri_remap_0_axi_dbg = ioremap(peri_0_axi_dbg, 0x10);
	if (!peri_remap_0_axi_dbg) {
		pr_info("[%s] peri_remap_0_axi_dbg(%x) ioremap fail\n",
			__func__, peri_0_axi_dbg);
		return 0;
	}
	ret = readl(peri_remap_0_axi_dbg);

	if (peri_remap_0_axi_dbg)
		iounmap(peri_remap_0_axi_dbg);

	return ret;
}

void mtk_uart_apdma_record_dbg(int record)
{
	struct mtk_chan *c = hub_dma_rx_chan;
	struct mtk_chan *record_chan = NULL;

	if (record == 0)
		record_chan = &db_chan;
	else
		record_chan = &db_chan2;

	record_chan->start_record_wpt =  mtk_uart_apdma_read(c, VFF_WPT);
	record_chan->start_record_rpt = mtk_uart_apdma_read(c, VFF_RPT);
	record_chan->start_int_flag =  mtk_uart_apdma_read(c, VFF_INT_FLAG);
	record_chan->start_int_en =  mtk_uart_apdma_read(c, VFF_INT_EN);
	record_chan->start_en =  mtk_uart_apdma_read(c, VFF_EN);
	record_chan->start_int_buf_size =  mtk_uart_apdma_read(c, VFF_INT_BUF_SIZE);
	record_chan->start_record_time = sched_clock();
	record_chan->peri_dbg = mtk_uart_apdma_get_peri_axi_status();
	record_chan->start_debug_states = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	record_chan->start_vff_thre = mtk_uart_apdma_read(c, VFF_THRE);
	record_chan->start_flush = mtk_uart_apdma_read(c, VFF_FLUSH);
	record_chan->start_addr = mtk_uart_apdma_read(c, VFF_ADDR);
	record_chan->start_stop = mtk_uart_apdma_read(c, VFF_STOP);
	record_chan->start_valid_size = mtk_uart_apdma_read(c, VFF_VALID_SIZE);
	record_chan->dir = c->dir;
}
EXPORT_SYMBOL(mtk_uart_apdma_record_dbg);

void mtk_uart_apdma_debug_dump(const char *debug_string)
{
	unsigned long starttime = db_chan.start_record_time;
	unsigned long endtime = db_chan2.start_record_time;
	unsigned long ns1 = do_div(starttime, 1000000000);
	unsigned long ns2 =  do_div(endtime, 1000000000);

	pr_info("[%s] %s - [%s %5lu.%06lu] Start: wpt=0x%x rpt=0x%x int_flag=0x%x int_en=0x%x "
		"en=0x%x int_buf_size=0x%x debug_states=0x%x vff_thre=0x%x flush=0x%x "
		"addr=0x%x stop=0x%x valid_size=0x%x | [%s %5lu.%06lu] End: wpt=0x%x rpt=0x%x "
		"int_flag=0x%x int_en=0x%x en=0x%x int_buf_size=0x%x debug_states=0x%x "
		"vff_thre=0x%x flush=0x%x addr=0x%x stop=0x%x valid_size=0x%x",
		__func__, debug_string,
		db_chan.dir == DMA_DEV_TO_MEM ? "RX" : "TX", (unsigned long)(starttime),
		ns1 / 1000,db_chan.start_record_wpt,
		db_chan.start_record_rpt,db_chan.start_int_flag,db_chan.start_int_en,db_chan.start_en,
		db_chan.start_int_buf_size, db_chan.start_debug_states,
		db_chan.start_vff_thre,db_chan.start_flush,
		db_chan.start_addr, db_chan.start_stop, db_chan.start_valid_size,

		db_chan2.dir == DMA_DEV_TO_MEM ? "RX" : "TX", (unsigned long)(endtime),
		ns2 / 1000,db_chan2.start_record_wpt,
		db_chan2.start_record_rpt,db_chan2.start_int_flag, db_chan2.start_int_en,db_chan2.start_en,
		db_chan2.start_int_buf_size, db_chan2.start_debug_states,
		db_chan2.start_vff_thre,db_chan2.start_flush, db_chan2.start_addr,
		db_chan2.start_stop, db_chan2.start_valid_size);
}
EXPORT_SYMBOL(mtk_uart_apdma_debug_dump);

void mtk_uart_apdma_data_dump(struct dma_chan *chan)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	u32 count = 0;
	u32 idx = 0;

	idx = c->rec_total < UART_RECORD_COUNT ? 0 : (c->rec_idx) % UART_RECORD_COUNT;

	while (count < min_t(u32, UART_RECORD_COUNT, c->rec_total)) {
		unsigned long long endtime = c->rec_info[idx].trans_time;
		unsigned long long durationtime = c->rec_info[idx].trans_duration_time;
		unsigned long ns = 0;
		unsigned long long elapseNs = do_div(durationtime, 1000000000);
		unsigned long long complete_time = c->rec_info[idx].complete_time;
		unsigned long complete_ns = do_div(complete_time, 1000000000);
#ifdef CONFIG_UART_DMA_DATA_RECORD
		u32 cnt = 0;
		u32 cyc = 0;
		u32 len = c->rec_info[idx].trans_len;
		unsigned char raw_buf[256*3 + 4];
		const unsigned char *ptr = c->rec_info[idx].rec_buf;
#endif

		ns = do_div(endtime, 1000000000);
		pr_info("[%s:%s] [begin: %5lu.%06lu] [%s: %5lu.%06llu] [exit_handler: %5lu.%06lu],"
			"irq_handler cpu:%d,pid:%d,comm:%s,idx=%d,total=%llu,wpt=0x%x,rpt=0x%x,"
			"len=%d,poll_cnt_rx=%d,vff_dbg=0x%x,copy_wpt=0x%x,wpt_a=0x%x,rpt_a=0x%x,"
			"vff_dbg_a=0x%x,len_a=0x%x,new_dbg=0x%x \n",
			__func__, c->dir == DMA_DEV_TO_MEM ? "dma_rx" : "dma_tx",
			(unsigned long)endtime, ns / 1000,
			c->dir == DMA_DEV_TO_MEM ? "enter_handler_t" : "elapsed_t",
			(unsigned long)durationtime, elapseNs/1000,
			(unsigned long)complete_time, complete_ns / 1000,
			c->rec_info[idx].irq_cur_cpu, c->rec_info[idx].irq_cur_pid,
			c->rec_info[idx].irq_cur_comm,idx, c->rec_total,
			c->rec_info[idx].wpt_reg, c->rec_info[idx].rpt_reg,
			c->rec_info[idx].trans_len, c->rec_info[idx].poll_cnt_rx,
			c->rec_info[idx].vff_dbg_reg, c->rec_info[idx].copy_wpt_reg,
			c->rec_info[idx].wpt_reg_a, c->rec_info[idx].rpt_reg_a,
			c->rec_info[idx].vff_dbg_reg_a, c->rec_info[idx].trans_len_a,
			c->rec_info[idx].new_vff_dbg);
#ifdef CONFIG_UART_DMA_DATA_RECORD
		if (len <= UART_RECORD_MAXLEN) {
			if (len > 256)
				len = 256;
			for (cyc = 0; cyc < len; cyc += 256) {
				u32 cnt_min = len - cyc < 256 ? len - cyc : 256;

				for (cnt = 0; cnt < cnt_min; cnt++)
					(void)snprintf(raw_buf + 3 * cnt, 4, "%02X ",
						ptr[cnt + cyc]);
				raw_buf[3*cnt] = '\0';
				if (c->dir == DMA_MEM_TO_DEV)/*log too much, remove RX data dump*/
					pr_info("[%s] [%s] Tx[%d] data = %s\n", __func__,
						c->dir == DMA_DEV_TO_MEM ? "dma_rx" : "dma_tx",
							cyc, raw_buf);
			}
		}
#endif
		idx++;
		idx = idx % UART_RECORD_COUNT;
		count++;
	}
}
EXPORT_SYMBOL(mtk_uart_apdma_data_dump);

int mtk_uart_get_apdma_rx_state(void)
{
	return atomic_read(&hub_dma_rx_chan->rxdma_state);
}
EXPORT_SYMBOL(mtk_uart_get_apdma_rx_state);

void mtk_uart_set_apdma_rx_state(bool enable)
{
	if (enable)
		atomic_inc(&hub_dma_rx_chan->rxdma_state);
	else
		atomic_dec(&hub_dma_rx_chan->rxdma_state);
}
EXPORT_SYMBOL(mtk_uart_set_apdma_rx_state);

bool mtk_uart_get_apdma_handler_state(void)
{
	bool state1 = true;
	bool state2 = true;

	irq_get_irqchip_state(hub_dma_rx_chan->irq, IRQCHIP_STATE_PENDING, &state1);
	irq_get_irqchip_state(hub_dma_rx_chan->irq, IRQCHIP_STATE_ACTIVE, &state2);
	return (state1 || state2);
}
EXPORT_SYMBOL(mtk_uart_get_apdma_handler_state);

void mtk_uart_set_apdma_rx_irq(bool enable)
{
	if (enable)
		mtk_uart_apdma_write(hub_dma_rx_chan, VFF_INT_EN, VFF_RX_INT_EN_B);
	else
		mtk_uart_apdma_write(hub_dma_rx_chan, VFF_INT_EN, VFF_INT_EN_CLR_B);
}
EXPORT_SYMBOL(mtk_uart_set_apdma_rx_irq);

/*
 * This function uses spin_lock to ensure the atomicity
 * of dma_clk_count operations.Other locations can guarantee the validity of
 * count by holding the spin_lock.
 * op:
 * 1: increment dma_clk_count
 * -1: decrement dma_clk_count
 */
static int mtk_uart_op_dma_clk_cnt(int op)
{
	unsigned long flags;
	bool clk_cnt_err = false;

	spin_lock_irqsave(&g_dma_clk_lock, flags);
	if (op == 1) {
		if (atomic_read(&dma_clk_count) < 0)
			clk_cnt_err = true;
		atomic_inc(&dma_clk_count);
	} else if (op == -1)
		atomic_dec(&dma_clk_count);

	spin_unlock_irqrestore(&g_dma_clk_lock, flags);

	if (clk_cnt_err)
		pr_info("[%s] dma_clk_count < 0\n", __func__);

	return atomic_read(&dma_clk_count);
}

void mtk_uart_set_apdma_clk(bool enable)
{
	int ret = 0;
	int count = 0;

	mutex_lock(&g_dma_clk_mutex);
	if (enable) {
		if (atomic_read(&dma_clk_count) == 0)
			ret = clk_prepare_enable(g_dma_clk);
		if (ret)
			pr_info("[%s] clk_prepare_enable fail\n", __func__);
		/*
		 * else condition include:
		 * 1. Clock prepare and enable succeeded.
		 * 2. If clock count is not zero, only increment the atomic counter.
		 */
		else
			mtk_uart_op_dma_clk_cnt(1);
	} else {
		count = mtk_uart_op_dma_clk_cnt(-1);
		if (count == 0) {
			mtk_uart_apdma_write(hub_dma_rx_chan, VFF_INT_EN, VFF_INT_EN_CLR_B);
			mtk_uart_apdma_write(hub_dma_rx_chan, VFF_INT_FLAG, VFF_RX_INT_CLR_B);
			clk_disable_unprepare(g_dma_clk);
		}
	}
	mutex_unlock(&g_dma_clk_mutex);
}
EXPORT_SYMBOL(mtk_uart_set_apdma_clk);

void mtk_uart_apdma_enable_vff(bool enable)
{
	int ret = 0;
	u32 vff_state = 0;
	u32 status;

	if (enable == false) {
		/* TX & RX vff stop */
		mtk_uart_apdma_write(hub_dma_tx_chan, VFF_STOP, VFF_STOP_B);
		ret = readx_poll_timeout(readl, hub_dma_tx_chan->base + VFF_EN,
			 status, !status, 10, 100);
		if (ret)
			pr_info("[%s]stop: fail, status=0x%x\n", __func__,
				mtk_uart_apdma_read(hub_dma_tx_chan, VFF_DEBUG_STATUS));
		mtk_uart_apdma_write(hub_dma_tx_chan, VFF_STOP, VFF_STOP_CLR_B);

		mtk_uart_apdma_write(hub_dma_rx_chan, VFF_STOP, VFF_STOP_B);
		ret = readx_poll_timeout(readl, hub_dma_rx_chan->base + VFF_EN,
			status, !status, 10, 100);
		if (ret)
			pr_info("[%s]stop: fail, status=0x%x\n", __func__,
				mtk_uart_apdma_read(hub_dma_rx_chan, VFF_DEBUG_STATUS));
		mtk_uart_apdma_write(hub_dma_rx_chan, VFF_STOP, VFF_STOP_CLR_B);
	} else {
		/* enable RX VFF */
		vff_state = mtk_uart_apdma_read(hub_dma_rx_chan, VFF_EN);
		if (vff_state) {
			pr_info("[%s] :tx_chan addr1[0x%x], tx_chan addr2[0x%x], "
				"rx_chan addr1[0x%x],rx_chan addr2[0x%x]\n",
				__func__, mtk_uart_apdma_read(hub_dma_tx_chan, VFF_ADDR),
				mtk_uart_apdma_read(hub_dma_tx_chan, VFF_4G_SUPPORT),
				mtk_uart_apdma_read(hub_dma_rx_chan, VFF_ADDR),
				mtk_uart_apdma_read(hub_dma_rx_chan, VFF_4G_SUPPORT));
		}
		mtk_uart_apdma_write(hub_dma_rx_chan, VFF_RPT, 0x0);
		mtk_uart_apdma_write(hub_dma_rx_chan, VFF_THRE, VFF_RX_THRE(g_vff_sz));
		mtk_uart_apdma_write(hub_dma_rx_chan, VFF_EN, VFF_EN_B);
	}
}
EXPORT_SYMBOL(mtk_uart_apdma_enable_vff);

void mtk_uart_set_tx_res_status(int status)
{
	atomic_set(&tx_res_status, status);
}
EXPORT_SYMBOL(mtk_uart_set_tx_res_status);

int mtk_uart_get_tx_res_status(void)
{
	return atomic_read(&tx_res_status);
}
EXPORT_SYMBOL(mtk_uart_get_tx_res_status);

void mtk_uart_set_rx_res_status(int status)
{
	atomic_set(&rx_res_status, status);
}
EXPORT_SYMBOL(mtk_uart_set_rx_res_status);

int mtk_uart_get_rx_res_status(void)
{
	return atomic_read(&rx_res_status);
}
EXPORT_SYMBOL(mtk_uart_get_rx_res_status);

void mtk_uart_apdma_polling_rx_finish(void)
{
	u32 rx_status = 0, poll_cnt = MAX_POLL_CNT_RX;

	rx_status = mtk_uart_apdma_read(hub_dma_rx_chan, VFF_DEBUG_STATUS);
	while ((rx_status & VFF_RX_TRANS_FINISH_MASK) && poll_cnt) {
		udelay(1);
		rx_status = mtk_uart_apdma_read(hub_dma_rx_chan, VFF_DEBUG_STATUS);
		poll_cnt--;
	}

	rx_status = mtk_uart_apdma_read(hub_dma_rx_chan, VFF_DEBUG_STATUS);
	if (!poll_cnt && (rx_status & VFF_RX_TRANS_FINISH_MASK))
		pr_info("[WARN]poll cnt is exhausted, DEBUG_STATUS:0x%x\n", rx_status);
}
EXPORT_SYMBOL(mtk_uart_apdma_polling_rx_finish);

int mtk_uart_apdma_polling_tx_finish(void)
{
	int ret = 0, result = 0, dma_state = 0;
	u32 tx_data_cnt = 0, vff_valid_size = 0;
	u32 poll_cnt = MAX_POLL_CNT_TX;
	u32 poll_thread_cnt = DMA_TX_POLLING_CNT;
	bool is_irq_pending = true;
	bool is_irq_active = true;
	unsigned long long polling_start_time = 0;
	unsigned long long polling_end_time = 0;

	// Check apdma VFF valid size
	vff_valid_size = mtk_uart_apdma_read(hub_dma_tx_chan, VFF_VALID_SIZE);
	if (vff_valid_size != 0) {
		ret = readx_poll_timeout(readl, hub_dma_tx_chan->base + VFF_VALID_SIZE,
			vff_valid_size, vff_valid_size == 0, VFF_POLL_INTERVAL, VFF_POLL_TIMEOUT);
		pr_info("%s: polling vff done: valid_size: %d, ret: %d\n", __func__, vff_valid_size, ret);
		if(ret)
			return ret;
	}

	// Check apdma internal buf size
	tx_data_cnt = mtk_uart_apdma_read(hub_dma_tx_chan, VFF_INT_BUF_SIZE);
	if (tx_data_cnt != 0) {
		ret = readx_poll_timeout(readl, hub_dma_tx_chan->base + VFF_INT_BUF_SIZE,
			tx_data_cnt, tx_data_cnt == 0, IBUF_POLL_INTERVAL, IBUF_POLL_TIMEOUT);
		pr_info("%s: polling int buf done: data_cnt: %d, ret: %d\n", __func__, tx_data_cnt, ret);
		if(ret)
			return ret;
	}

	irq_get_irqchip_state(hub_dma_tx_chan->irq, IRQCHIP_STATE_PENDING, &is_irq_pending);
	while (is_irq_pending && (poll_cnt > 0)) {
		udelay(2);
		irq_get_irqchip_state(hub_dma_tx_chan->irq, IRQCHIP_STATE_PENDING, &is_irq_pending);
		poll_cnt--;
	}

	poll_cnt = MAX_POLL_CNT_TX;
	irq_get_irqchip_state(hub_dma_tx_chan->irq, IRQCHIP_STATE_ACTIVE, &is_irq_active);
	while (is_irq_active && (poll_cnt > 0)) {
		udelay(2);
		irq_get_irqchip_state(hub_dma_tx_chan->irq, IRQCHIP_STATE_ACTIVE, &is_irq_active);
		poll_cnt--;
	}

	if (is_irq_pending || is_irq_active) {
		pr_info("%s: irq_pending: %d, irq_active: %d\n", __func__, is_irq_pending, is_irq_active);
		result = -1;
	}

	polling_start_time = sched_clock();
	while (poll_thread_cnt) {
		dma_state = atomic_read(&hub_dma_tx_chan->txdma_state);
		if (dma_state == DMA_TX_RUNIMG) {
			usleep_range(1000, 1500);
			poll_thread_cnt--;
		} else
			break;
	}
	polling_end_time = sched_clock();
	if (poll_thread_cnt == 0) {
		pr_info("%s: Error: dma_state[%d], polling_time[%lld]!!\n",
			 __func__, dma_state,
			 polling_end_time - polling_start_time);
		result = -1;
	}

	return result;
}
EXPORT_SYMBOL(mtk_uart_apdma_polling_tx_finish);
#endif

void mtk_uart_rx_setting(struct dma_chan *chan, int copied, int total)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	u32 rpt_old, rpt_new, vff_sz;

	if (total > copied) {
		vff_sz = c->cfg.src_port_window_size;
		rpt_old = mtk_uart_apdma_read(c, VFF_RPT);
		rpt_new = rpt_old + (u32)copied;
		if ((rpt_new & vff_sz) == vff_sz)
			rpt_new = (rpt_new - vff_sz) ^ VFF_RING_WRAP;
		c->irq_wg = rpt_new;
	}
	/* Flush before update vff_rpt */
	mb();
	/* Let DMA start moving data */
	mtk_uart_apdma_write(c, VFF_RPT, c->irq_wg);

}
EXPORT_SYMBOL(mtk_uart_rx_setting);

void mtk_uart_get_apdma_rpt(struct dma_chan *chan, u32 *rpt)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	u32 idx = 0;

	*rpt = c->cur_rpt & VFF_RING_SIZE;
	idx = (u32)((c->rec_idx - 1 + UART_RECORD_COUNT) % UART_RECORD_COUNT);
	c->rec_info[idx].copy_wpt_reg = mtk_uart_apdma_read(c, VFF_WPT);
}
EXPORT_SYMBOL(mtk_uart_get_apdma_rpt);

static void mtk_uart_apdma_start_tx(struct mtk_chan *c)
{
	struct mtk_uart_apdmadev *mtkd =
				to_mtk_uart_apdma_dev(c->vc.chan.device);
	struct mtk_uart_apdma_desc *d = c->desc;
	struct dma_chan *chan = NULL;
	u32 wpt, vff_sz, left_data, rst_status;
	u32 idx = 0;
	int poll_cnt = DMA_MAX_POLLING_CNT;
	int ret = 0;
	u32 dma_reg_buf[DMA_LOG_BUF_SIZE];
	u32 flush_flag = 0, poll_flush_cnt = MAX_FLUSH_CNT;

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (c->is_hub_port) {
		if (!mtk_uart_get_tx_res_status()) {
			mtk_uart_apdma_set_fail_info(c, DMA_TXERR_NOT_TX_REQUEST); /* tx_request is not set */
			return;
		}
	}
#endif
	chan = &c->vc.chan;
	vff_sz = c->cfg.dst_port_window_size;

	left_data = mtk_uart_apdma_read(c, VFF_INT_BUF_SIZE);
	while ((left_data != 0) && (poll_cnt > 0)) {
		udelay(2);
		left_data = mtk_uart_apdma_read(c, VFF_INT_BUF_SIZE);
		poll_cnt--;
	}

	if (poll_cnt == 0) {
		mtk_uart_apdma_set_fail_info(c, DMA_TXERR_POLL_CNT); /* poll_cnt ==0 */
		return;
	}

	if (c->chan_desc_count <= 0) {
		mtk_uart_apdma_set_fail_info(c, DMA_TXERR_DESC_CNT); /* chan_desc_count <=0 */
		return;
	}
	wpt = mtk_uart_apdma_read(c, VFF_ADDR);
	if (wpt == ((u32)d->addr)) {
		mtk_uart_apdma_write(c, VFF_ADDR, 0);
		mtk_uart_apdma_write(c, VFF_THRE, 0);
		mtk_uart_apdma_write(c, VFF_LEN, 0);
		mtk_uart_apdma_write(c, VFF_RST, VFF_WARM_RST_B);
		/* Make sure cmd sequence */
		mb();
		udelay(1);
		rst_status = mtk_uart_apdma_read(c, VFF_RST);
		if (rst_status != 0) {
			udelay(5);
			mtk_uart_apdma_set_fail_info(c, DMA_TXERR_RESET_FAIL); /* apdma reset fail */
		}
	}

	if (!mtk_uart_apdma_read(c, VFF_LEN)) {
		mtk_uart_apdma_write(c, VFF_ADDR, d->addr);
		mtk_uart_apdma_write(c, VFF_LEN, vff_sz);
		mtk_uart_apdma_write(c, VFF_THRE, VFF_TX_THRE(vff_sz));
		mtk_uart_apdma_write(c, VFF_WPT, 0);
		mtk_uart_apdma_write(c, VFF_INT_FLAG, VFF_TX_INT_CLR_B);

		if (mtkd->support_bits > VFF_ORI_ADDR_BITS_NUM)
			mtk_uart_apdma_write(c, VFF_4G_SUPPORT,
					upper_32_bits(d->addr));
	}

	mtk_uart_apdma_write(c, VFF_EN, VFF_EN_B);
	if (mtk_uart_apdma_read(c, VFF_EN) != VFF_EN_B)
		mtk_uart_apdma_set_fail_info(c, DMA_TXERR_ENABLE_FAIL); /* Enable TX fail */

	if (!mtk_uart_apdma_read(c, VFF_LEFT_SIZE)) {
		mtk_uart_apdma_write(c, VFF_INT_EN, VFF_TX_INT_EN_B);
		return;
	}

	wpt = mtk_uart_apdma_read(c, VFF_WPT);

	idx = (u32)(c->rec_idx % UART_RECORD_COUNT);
	c->rec_idx++;
	c->rec_idx = (u32)(c->rec_idx % UART_RECORD_COUNT);
	c->rec_total++;

	c->rec_info[idx].wpt_reg = wpt;
	c->rec_info[idx].rpt_reg = mtk_uart_apdma_read(c, VFF_RPT);
	c->rec_info[idx].trans_len = c->desc->avail_len;
	c->rec_info[idx].trans_time = sched_clock();

	c->rec_info[idx].irq_cur_pid = current->pid;
	memcpy(c->rec_info[idx].irq_cur_comm, current->comm,
		sizeof(c->rec_info[idx].irq_cur_comm));
	c->rec_info[idx].irq_cur_comm[15] = 0;
	c->rec_info[idx].irq_cur_cpu = raw_smp_processor_id();

#ifdef CONFIG_UART_DMA_DATA_RECORD
	if (d->vd.tx.callback_param != NULL) {
		struct uart_8250_port *p = (struct uart_8250_port *)d->vd.tx.callback_param;
		struct uart_state *u_state = p->port.state;

		if (u_state != NULL) {
			int tx_size = kfifo_len(&u_state->port.xmit_fifo);
			int dump_len = min(tx_size, UART_RECORD_MAXLEN);
			if (c->rec_info[idx].trans_len <= UART_RECORD_MAXLEN) {
				ret = kfifo_out_peek(&u_state->port.xmit_fifo,c->rec_info[idx].rec_buf,
					min((u32)dump_len, c->rec_info[idx].trans_len));
				if(ret <= 0)
					mtk_uart_apdma_set_fail_info(c, DMA_TXERR_KFIFO_OP_ERR);
			}
		} else
			mtk_uart_apdma_set_fail_info(c, DMA_TXERR_U_STATE); /* !u_state */
	}
#endif

	wpt += c->desc->avail_len;
	if ((wpt & VFF_RING_SIZE) == vff_sz)
		wpt = (wpt & VFF_RING_WRAP) ^ VFF_RING_WRAP;

	/* Flush before update vff_wpt */
	mb();
	/* Let DMA start moving data */
	mtk_uart_apdma_write(c, VFF_WPT, wpt);

	/* HW auto set to 0 when left size >= threshold */
	mtk_uart_apdma_write(c, VFF_INT_EN, VFF_TX_INT_EN_B);
	if (!mtk_uart_apdma_read(c, VFF_FLUSH)) {
		mtk_uart_apdma_write(c, VFF_FLUSH, VFF_FLUSH_B);
		flush_flag = mtk_uart_apdma_read(c, VFF_FLUSH);
		if (c->is_hub_port) {
			while ((flush_flag != 0) && (poll_flush_cnt > 0)) {
				udelay(4);
				flush_flag = mtk_uart_apdma_read(c, VFF_FLUSH);
				poll_flush_cnt--;
			}
			if (poll_flush_cnt <= 0) {
				mtk_save_uart_apdma_reg(chan,dma_reg_buf);
				mtk_uart_apdma_set_fail_info(c, DMA_TXERR_FLUSH_FAIL);
				memcpy(c->dma_debug_buf,dma_reg_buf,sizeof(dma_reg_buf));
			}
		}
	}
}

static void mtk_uart_apdma_start_rx(struct mtk_chan *c)
{
	struct mtk_uart_apdmadev *mtkd =
				to_mtk_uart_apdma_dev(c->vc.chan.device);
	struct mtk_uart_apdma_desc *d = c->desc;
	u32 vff_sz;
	int idx;

	if (!d) {
		mtk_uart_apdma_set_fail_info(c, DMA_RXERR_D_STATE); /* FIX ME1! */
		return;
	}
	idx = (u32)(c->rec_idx % UART_RECORD_COUNT);
	c->rec_info[idx].trans_time = sched_clock();

	vff_sz = c->cfg.src_port_window_size;
	g_vff_sz = vff_sz;
	if (!mtk_uart_apdma_read(c, VFF_LEN)) {
		mtk_uart_apdma_write(c, VFF_ADDR, d->addr);
		mtk_uart_apdma_write(c, VFF_LEN, vff_sz);
		mtk_uart_apdma_write(c, VFF_THRE, VFF_RX_THRE(vff_sz));
		mtk_uart_apdma_write(c, VFF_RPT, 0);
		mtk_uart_apdma_write(c, VFF_INT_FLAG, VFF_RX_INT_CLR_B);

		if (mtkd->support_bits > VFF_ORI_ADDR_BITS_NUM)
			mtk_uart_apdma_write(c, VFF_4G_SUPPORT,
					upper_32_bits(d->addr));
	}

	mtk_uart_apdma_write(c, VFF_RX_FLOWCTL_THRE, VFF_RX_FLOWCTL_THRE_SIZE);

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if ((mtkd->support_hub) && (mtkd->support_wakeup) && (c->is_hub_port)) {
		if (mtk_uart_get_rx_res_status())
			mtk_uart_apdma_write(c, VFF_INT_EN, VFF_RX_INT_EN_B);
	} else {
		mtk_uart_apdma_write(c, VFF_INT_EN, VFF_RX_INT_EN_B);
	}
#else
	mtk_uart_apdma_write(c, VFF_INT_EN, VFF_RX_INT_EN_B);
#endif
	mtk_uart_apdma_write(c, VFF_EN, VFF_EN_B);
	if (mtk_uart_apdma_read(c, VFF_EN) != VFF_EN_B)
		mtk_uart_apdma_set_fail_info(c, DMA_RX_ENABLE_FAIL); /* Enable RX fail */
}

/* vchan_cookie_complete use irq_thread */
static inline void vchan_cookie_complete_thread_irq(struct virt_dma_desc *vd)
{
	struct virt_dma_chan *vc = to_virt_chan(vd->tx.chan);
	dma_cookie_t cookie;

	cookie = vd->tx.cookie;
	dma_cookie_complete(&vd->tx);
	dev_vdbg(vc->chan.device->dev, "txd %p[%x]: marked complete\n",
		 vd, cookie);
	list_add_tail(&vd->node, &vc->desc_completed);
}

static int mtk_uart_apdma_rx_retry(struct mtk_chan *c, struct mtk_uart_apdma_desc *d)
{
	u32 left_data = 0;
	u32 len = 0, wg = 0, rg = 0, cnt = 0, poll_cnt = MAX_RETRY_RX_CNT;
	u32 idx = 0;

	if (!d || !c) {
		mtk_uart_apdma_set_fail_info(c, DMA_RXERR_DESC_NULL);
		return DMA_RXERR_DESC_NULL;
	}

	if (c->rx_chan_retry != 1)
		return 0;

	mtk_uart_apdma_write(c, VFF_EN, VFF_EN_B);

	left_data = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	while (((left_data & DBG_STAT_WD_ACT) == DBG_STAT_WD_ACT) && (poll_cnt > 0)) {
		udelay(2);
		left_data = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
		poll_cnt--;
	}

	mtk_uart_apdma_write(c, VFF_EN, VFF_EN_CLR_B);

	if (poll_cnt <= 0) {
		mtk_uart_apdma_set_fail_info(c, DMA_RXERR_DESC_NULL);
		return DMA_RXERR_RETRY_FAIL;
	}

	len = c->cfg.src_port_window_size;
	rg = mtk_uart_apdma_read(c, VFF_RPT);
	wg = mtk_uart_apdma_read(c, VFF_WPT);
	cnt = (wg & VFF_RING_SIZE) - (rg & VFF_RING_SIZE);

	/*
	 * The buffer is ring buffer. If wrap bit different,
	 * represents the start of the next cycle for WPT
	 */
	if ((rg ^ wg) & VFF_RING_WRAP)
		cnt += len;

	/*update current rx_status*/
	c->rx_status = d->avail_len - cnt;
	c->irq_wg = wg;
	c->cur_rpt = rg;

	idx = (u32)((c->rec_idx - 1 + UART_RECORD_COUNT) % UART_RECORD_COUNT);
	c->rec_info[idx].wpt_reg_a = wg;
	c->rec_info[idx].rpt_reg_a = rg;
	c->rec_info[idx].vff_dbg_reg_a = left_data;
	c->rec_info[idx].trans_len_a = cnt;
	c->rec_info[idx].poll_cnt_rx = poll_cnt;

	pr_info("[%s]: rx_retry polling success, polling_cnt: %d\n", __func__, poll_cnt);

	return 0;
}

/* vchan_complete use irq_thread */
static irqreturn_t vchan_complete_thread_irq(int irq, void *dev_id)
{
	struct dma_chan *chan = (struct dma_chan *)dev_id;
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	struct mtk_uart_apdma_desc *d = c->desc;
	struct virt_dma_chan *vc = to_virt_chan(d->vd.tx.chan);
	struct virt_dma_desc *vd, *_vd;
	struct dmaengine_desc_callback cb;
	u32 idx = 0;
	u32 wpt = 0;
	u32 rpt = 0;
	unsigned long long recv_sec = 0;
	unsigned long long recv_ns = 0;
	unsigned long long start_sec = 0;
	unsigned long long end_sec = 0;
	unsigned long long start_ns = 0;
	unsigned long long end_ns = 0;
	unsigned long long cost_time = 0;
	int rx_retey_ret = 0;

	LIST_HEAD(head);

	if (c->dir == DMA_DEV_TO_MEM) {
		rx_retey_ret = mtk_uart_apdma_rx_retry(c, d);
		if (rx_retey_ret < 0)
			pr_info("[%s]: rx_retry fail, ret: %d\n", __func__, rx_retey_ret);
	}

	if (c->dir == DMA_MEM_TO_DEV) {
		idx = c->cur_rec_idx;
		rpt = c->cur_rpt;
	} else {
		idx = (u32)((c->rec_idx - 1 + UART_RECORD_COUNT) % UART_RECORD_COUNT);
		start_sec = sched_clock();
		wpt =  mtk_uart_apdma_read(c, VFF_WPT);
	}

	spin_lock_irq(&vc->lock);
	list_splice_tail_init(&vc->desc_completed, &head);
	vd = vc->cyclic;
	if (vd) {
		vc->cyclic = NULL;
		dmaengine_desc_get_callback(&vd->tx, &cb);
	} else {
		memset(&cb, 0, sizeof(cb));
	}
	spin_unlock_irq(&vc->lock);

	dmaengine_desc_callback_invoke(&cb, &vd->tx_result);

	list_for_each_entry_safe(vd, _vd, &head, node) {
		dmaengine_desc_get_callback(&vd->tx, &cb);

		list_del(&vd->node);
		dmaengine_desc_callback_invoke(&cb, &vd->tx_result);
		vchan_vdesc_fini(vd);
	}
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (c->dir == DMA_MEM_TO_DEV && c->is_hub_port)
		atomic_set(&hub_dma_tx_chan->txdma_state, DMA_TX_DONE);
#endif
	c->rec_info[idx].complete_time = sched_clock();

	if ((c->dir == DMA_DEV_TO_MEM) && (c->rec_info[idx].trans_len >= UART_RX_DUMP_MAXLEN)) {
		recv_sec = c->rec_info[idx].trans_duration_time;
		recv_ns = do_div(recv_sec, 1000000000);
		start_ns = do_div(start_sec, 1000000000);
		end_sec = c->rec_info[idx].complete_time;
		end_ns = do_div(end_sec, 1000000000);
		pr_info("rx h_t:[%5lu.%06llu], cb_s:[%5lu.%06llu], cb_e:[%5lu.%06llu], wpt:0x%x, len:%d\n",
			(unsigned long)recv_sec, recv_ns / 1000, (unsigned long)start_sec, start_ns / 1000,
			(unsigned long)end_sec, end_ns / 1000, wpt, c->rec_info[idx].trans_len);
	} else if ((c->dir == DMA_MEM_TO_DEV)
		&& ((c->rec_info[idx].trans_len == UART_TX_DUMP_MINLEN)
			|| (c->rec_info[idx].trans_len >= UART_TX_DUMP_MAXLEN))) {
		start_sec = c->rec_info[idx].trans_time;
		end_sec = c->rec_info[idx].complete_time;
		cost_time = end_sec - start_sec;
		start_ns = do_div(start_sec, 1000000000);
		recv_sec = c->rec_info[idx].trans_duration_time;
		recv_ns = do_div(recv_sec, 1000000000);
		end_ns = do_div(end_sec, 1000000000);
		if (cost_time > 10000000)
			pr_info("tx s_t:[%5lu.%06llu], h_t:[%5lu.%06llu], cb_e:[%5lu.%06llu],"
				"rpt:0x%x, len:%d, cost_time: %llu\n",
				(unsigned long)start_sec, start_ns / 1000,
				(unsigned long)recv_sec, recv_ns / 1000,
				(unsigned long)end_sec, end_ns / 1000,
				rpt, c->rec_info[idx].trans_len, cost_time);
	} else
		return IRQ_HANDLED;

	return IRQ_HANDLED;
}

static int mtk_uart_apdma_tx_handler(struct mtk_chan *c)
{
	struct mtk_uart_apdma_desc *d = c->desc;
	u32 idx = (c->rec_idx - 1 + UART_RECORD_COUNT) % UART_RECORD_COUNT;

	c->cur_rec_idx = idx;

	mtk_uart_apdma_write(c, VFF_INT_FLAG, VFF_TX_INT_CLR_B);
	if (unlikely(!d))
		return -EINVAL;
	mtk_uart_apdma_write(c, VFF_INT_EN, VFF_INT_EN_CLR_B);
	mtk_uart_apdma_write(c, VFF_EN, VFF_EN_CLR_B);
	c->cur_rpt =  mtk_uart_apdma_read(c, VFF_RPT);

	list_del(&d->vd.node);
	vchan_cookie_complete_thread_irq(&d->vd);
	c->rec_info[idx].trans_duration_time = sched_clock() - c->rec_info[idx].trans_time;
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (c->dir == DMA_MEM_TO_DEV && c->is_hub_port)
		atomic_set(&hub_dma_tx_chan->txdma_state, DMA_TX_RUNIMG);
#endif
	return 0;
}

static int mtk_uart_apdma_rx_handler(struct mtk_chan *c)
{
	struct mtk_uart_apdma_desc *d = c->desc;
	u32 len, wg, rg, left_data, new_dbg;
	int cnt;
	u32 idx = 0;
	unsigned long long wait_apdma_time = 0;
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	struct mtk_uart_apdmadev *mtkd =
		to_mtk_uart_apdma_dev(c->vc.chan.device);
#endif

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (mtkd->support_wakeup && c->is_hub_port) {
		if (atomic_read(&dma_clk_count) == 0) {
			pr_info("[%s]: dma_clk_count == 0\n", __func__);
			return -EINVAL;
		}
		mtk_uart_set_apdma_rx_state(true);
	}
#endif
	new_dbg = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	flag_state = mtk_uart_apdma_read(c, VFF_INT_FLAG);
	mtk_uart_apdma_write(c, VFF_INT_FLAG, VFF_RX_INT_CLR_B);

	left_data = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	wait_apdma_time = ktime_get_ns();
	while (((left_data & DBG_STAT_WD_ACT) == DBG_STAT_WD_ACT) &&
			((ktime_get_ns() - wait_apdma_time) < MAX_POLLING_RX_T)) {
		left_data = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	}
	if ((left_data & DBG_STAT_WD_ACT) == DBG_STAT_WD_ACT)
		c->rx_chan_retry = 1;
	else
		c->rx_chan_retry = 0;

	//Read VFF_VALID_FLAG value
	mb();

	if (!mtk_uart_apdma_read(c, VFF_VALID_SIZE)) {
		num++;
	#if IS_ENABLED(CONFIG_MTK_UARTHUB)
		if (mtkd->support_wakeup  && c->is_hub_port)
			mtk_uart_set_apdma_rx_state(false);
	#endif
		return -EINVAL;
	}
	num = 0;
	mtk_uart_apdma_write(c, VFF_EN, VFF_EN_CLR_B);
	mtk_uart_apdma_write(c, VFF_INT_EN, VFF_INT_EN_CLR_B);

	len = c->cfg.src_port_window_size;
	rg = mtk_uart_apdma_read(c, VFF_RPT);
	wg = mtk_uart_apdma_read(c, VFF_WPT);
	cnt = (wg & VFF_RING_SIZE) - (rg & VFF_RING_SIZE);

	/*
	 * The buffer is ring buffer. If wrap bit different,
	 * represents the start of the next cycle for WPT
	 */
	if ((rg ^ wg) & VFF_RING_WRAP)
		cnt += len;

	c->rx_status = d->avail_len - cnt;
	c->irq_wg = wg;
	c->cur_rpt = rg;

	idx = (u32)(c->rec_idx % UART_RECORD_COUNT);
	c->rec_idx++;
	c->rec_idx = (u32)(c->rec_idx % UART_RECORD_COUNT);
	c->rec_total++;

	c->rec_info[idx].vff_dbg_reg = left_data;
	c->rec_info[idx].new_vff_dbg = new_dbg;
	c->rec_info[idx].wpt_reg = wg;
	c->rec_info[idx].rpt_reg = rg;
	c->rec_info[idx].trans_len = cnt;
	c->rec_info[idx].trans_duration_time = sched_clock();
	c->rec_info[idx].irq_cur_pid = current->pid;
	memcpy(c->rec_info[idx].irq_cur_comm, current->comm,
		sizeof(c->rec_info[idx].irq_cur_comm));
	c->rec_info[idx].irq_cur_comm[15] = 0;
	c->rec_info[idx].irq_cur_cpu = raw_smp_processor_id();

	list_del(&d->vd.node);
	vchan_cookie_complete_thread_irq(&d->vd);
	return 0;
}

static irqreturn_t mtk_uart_apdma_irq_handler(int irq, void *dev_id)
{
	struct dma_chan *chan = (struct dma_chan *)dev_id;
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	enum dma_transfer_direction current_dir;
	u32 current_irq;
	bool dump_tx_err = false;
	int ret = -EINVAL;
	//unsigned long flags;

	//spin_lock_irqsave(&c->vc.lock, flags);
	spin_lock(&c->vc.lock);
	current_dir = c->dir;
	current_irq = c->irq;
	if (c->dir == DMA_DEV_TO_MEM)
		ret = mtk_uart_apdma_rx_handler(c);
	else if (c->dir == DMA_MEM_TO_DEV) {
		if (unlikely(!c->desc))
			dump_tx_err = true;
		ret = mtk_uart_apdma_tx_handler(c);
	}
	//spin_unlock_irqrestore(&c->vc.lock, flags);
	spin_unlock(&c->vc.lock);
	if (current_dir == DMA_DEV_TO_MEM) {
		if ((num != 2) && (num % 5000 == 2))
			pr_debug("debug: %s: VFF_VALID_SIZE=0, num[%llu], flag_state[0x%x]\n",
				__func__, num, flag_state);
	} else if (current_dir == DMA_MEM_TO_DEV) {
		if (dump_tx_err)
			pr_info("debug: %s: TX[%d] FIX ME!", __func__, current_irq);
	}
	if (ret != 0)
		return IRQ_HANDLED;
	return IRQ_WAKE_THREAD;
}

static int mtk_uart_apdma_alloc_chan_resources(struct dma_chan *chan)
{
	struct mtk_uart_apdmadev *mtkd = NULL;
	struct mtk_chan *c = NULL;
	u32 status;
	u32 reg_buf[DMA_LOG_BUF_SIZE];
	int ret;

	if (!chan || !chan->device) {
		pr_err("[%s] chan or device is NULL!\n", __func__);
		return -EINVAL;
	}
	mtkd = to_mtk_uart_apdma_dev(chan->device);
	if (!mtkd) {
		pr_err("[%s] mtkd is NULL!\n", __func__);
		return -EINVAL;
	}
	c = to_mtk_uart_apdma_chan(chan);
	if (!c) {
		pr_err("[%s] mtk chan is NULL!\n", __func__);
		return -EINVAL;
	}

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (mtkd->support_hub && c->is_hub_port) {
		if (mtkd->support_wakeup)
			mtk_uart_set_apdma_clk(true);
	} else {
		/* non-support uarthub line can be enabled/disabled clk with alloc and free */
		ret = clk_prepare_enable(mtkd->clk);
		if (ret) {
			pr_info("[%s]:clk_prepare_enable fail\n", __func__);
			return ret;
		}
		pr_info("%s, enable clk\n", __func__);
	}
#else
	/* non-support uarthub line can be enabled/disabled clk with alloc and free */
	ret = clk_prepare_enable(mtkd->clk);
	if (ret) {
		pr_info("[%s]:clk_prepare_enable fail[%d]\n", __func__, ret);
		return ret;
	}
	pr_info("%s, enable clk\n", __func__);
#endif

	mtk_save_uart_apdma_reg(chan, reg_buf);
	if (c->dir == DMA_MEM_TO_DEV) {
		mtk_uart_apdma_write(c, VFF_INT_EN, 0);
		mtk_uart_apdma_write(c, VFF_ADDR, 0);
		mtk_uart_apdma_write(c, VFF_THRE, 0xFFFF);
		mtk_uart_apdma_write(c, VFF_WPT, 0);
		mtk_uart_apdma_write(c, VFF_LEN, 0);
		mtk_uart_apdma_write(c, VFF_RST, VFF_WARM_RST_B);
	} else {
		mtk_uart_apdma_write(c, VFF_ADDR, 0);
		mtk_uart_apdma_write(c, VFF_THRE, 0);
		mtk_uart_apdma_write(c, VFF_LEN, 0);
		mtk_uart_apdma_write(c, VFF_RST, VFF_WARM_RST_B);
	}
	if (mtkd->support_bits > VFF_ORI_ADDR_BITS_NUM)
		mtk_uart_apdma_write(c, VFF_4G_SUPPORT, VFF_4G_SUPPORT_CLR_B);

	ret = readx_poll_timeout(readl, c->base + VFF_EN,
			  status, !status, 10, 100);

	if (c->dir == DMA_MEM_TO_DEV)
		mtk_uart_apdma_write(c, VFF_THRE, 0);

	if (ret)
		goto err_out;

	ret = request_threaded_irq(c->irq, mtk_uart_apdma_irq_handler,
			vchan_complete_thread_irq,
			IRQF_TRIGGER_NONE, KBUILD_MODNAME, chan);
	if (ret < 0) {
		dev_err(chan->device->dev, "Can't request dma IRQ[%d]\n", ret);
		ret = -EINVAL;
		goto err_out;
	}

	ret = enable_irq_wake(c->irq);
	if (ret) {
		dev_info(chan->device->dev, "Can't enable dma IRQ wake\n");
		ret = -EINVAL;
		goto err_out;
	}

	pr_info("[%s] Before: flag[0x%x] int_en[0x%x] en[0x%x] flush[0x%x] addr[0x%x] "
		"len[0x%x] thre[0x%x] wpt[0x%x] rpt[0x%x] int_sz[0x%x] valid_sz[0x%x] "
		"left_sz[0x%x] debug[0x%x] add2[0x%x] "
		"After: flag[0x%x] int_en[0x%x] en[0x%x] flush[0x%x] addr[0x%x] "
		"len[0x%x] thre[0x%x] wpt[0x%x] rpt[0x%x] int_sz[0x%x] valid_sz[0x%x] "
		"left_sz[0x%x] debug[0x%x] add2[0x%x]\n",
		__func__, reg_buf[0], reg_buf[1],reg_buf[2],reg_buf[3],
		reg_buf[4],reg_buf[5],reg_buf[6],reg_buf[7],reg_buf[8],
		reg_buf[9],reg_buf[10],reg_buf[11],reg_buf[12],reg_buf[13],
		mtk_uart_apdma_read(c, VFF_INT_FLAG),mtk_uart_apdma_read(c, VFF_INT_EN),
		mtk_uart_apdma_read(c, VFF_EN),mtk_uart_apdma_read(c, VFF_FLUSH),
		mtk_uart_apdma_read(c, VFF_ADDR),mtk_uart_apdma_read(c, VFF_LEN),
		mtk_uart_apdma_read(c, VFF_THRE),mtk_uart_apdma_read(c, VFF_WPT),
		mtk_uart_apdma_read(c, VFF_RPT),mtk_uart_apdma_read(c, VFF_INT_BUF_SIZE),
		mtk_uart_apdma_read(c, VFF_VALID_SIZE),mtk_uart_apdma_read(c, VFF_LEFT_SIZE),
		mtk_uart_apdma_read(c, VFF_DEBUG_STATUS),mtk_uart_apdma_read(c, VFF_4G_SUPPORT));
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (mtkd->support_hub && (mtkd->support_wakeup) && c->is_hub_port)
		mtk_uart_set_apdma_clk(false);
#endif
	return ret;

err_out:
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (mtkd->support_hub && (mtkd->support_wakeup) && c->is_hub_port)
		mtk_uart_set_apdma_clk(false);
	else {
		clk_disable_unprepare(mtkd->clk);
		pr_info("[%s]err hanle: disable clk\n", __func__);
	}
#else
	clk_disable_unprepare(mtkd->clk);
	pr_info("[%s]err hanle: disable clk\n", __func__);
#endif
	return ret;
}

static void mtk_uart_apdma_free_chan_resources(struct dma_chan *chan)
{
	struct mtk_uart_apdmadev *mtkd = to_mtk_uart_apdma_dev(chan->device);
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);

	free_irq(c->irq, chan);

	tasklet_kill(&c->vc.task);

	if (c->chan_desc_count > 0)
		pr_info("[WARN] %s, c->chan_desc_count[%d]\n", __func__, c->chan_desc_count);
	vchan_free_chan_resources(&c->vc);

	if (!c->is_hub_port) {
		clk_disable_unprepare(mtkd->clk);
		pr_info("%s, disable clk\n", __func__);
	}
}

static enum dma_status mtk_uart_apdma_tx_status(struct dma_chan *chan,
					 dma_cookie_t cookie,
					 struct dma_tx_state *txstate)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	enum dma_status ret;

	ret = dma_cookie_status(chan, cookie, txstate);
	if (!txstate)
		return ret;

	dma_set_residue(txstate, c->rx_status);

	return ret;
}

/*
 * dmaengine_prep_slave_single will call the function. and sglen is 1.
 * 8250 uart using one ring buffer, and deal with one sg.
 */
static struct dma_async_tx_descriptor *mtk_uart_apdma_prep_slave_sg
	(struct dma_chan *chan, struct scatterlist *sgl,
	u32 sglen, enum dma_transfer_direction dir,
	unsigned long tx_flags, void *context)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	struct mtk_uart_apdma_desc *d;
	u32 poll_cnt = 0;
	u32 idx_vd = 0;
	unsigned long flags;

	if (!is_slave_direction(dir) || sglen != 1) {
		pr_info("%s is_slave_direction: %d, sglen: %d\n",
			__func__, is_slave_direction(dir), sglen);
		return NULL;
	}

	/* Now allocate and setup the descriptor */
	d = kzalloc(sizeof(*d), GFP_NOWAIT);
	while ((!d) && (poll_cnt < DMA_MAX_POLLING_CNT)) {
		udelay(4);
		d = kzalloc(sizeof(*d), GFP_NOWAIT);
		poll_cnt++;
	}
	if (!d) {
		for (idx_vd = 0; idx_vd < MAX_GLOBAL_VD_COUNT; idx_vd++) {
			if (c->c_desc[idx_vd].is_using == false) {
				d = &(c->c_desc[idx_vd]);
				d->is_using = true;
				d->is_global_vd = true;
				break;
			}
		}
		if (idx_vd >= MAX_GLOBAL_VD_COUNT) {
			pr_info("%s kzalloc fail cnt:%d, no_global_vd\n", __func__, poll_cnt);
			return NULL;
		}
	} else {
		d->is_global_vd = false;
	}

	d->avail_len = sg_dma_len(sgl);
	d->addr = sg_dma_address(sgl);
	c->dir = dir;
	spin_lock_irqsave(&c->dma_lock, flags);
	c->chan_desc_count++;
	spin_unlock_irqrestore(&c->dma_lock, flags);
	return vchan_tx_prep(&c->vc, &d->vd, tx_flags);
}

static void mtk_uart_apdma_issue_pending(struct dma_chan *chan)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);
	struct virt_dma_desc *vd;
	unsigned long flags;
	int debug_value = 0;

	spin_lock_irqsave(&c->vc.lock, flags);
	mtk_uart_apdma_set_fail_info(c, DMA_DEFAULT_VALUE);
	if (vchan_issue_pending(&c->vc)) {
		vd = vchan_next_desc(&c->vc);
		c->desc = to_mtk_uart_apdma_desc(&vd->tx);

		if (c->dir == DMA_DEV_TO_MEM)
			mtk_uart_apdma_start_rx(c);
		else if (c->dir == DMA_MEM_TO_DEV)
			mtk_uart_apdma_start_tx(c);
	}
	debug_value = c->chan_debug_value;
	spin_unlock_irqrestore(&c->vc.lock, flags);
	if (debug_value) {
		pr_info("[WARN]%s, debug_value[0x%x]\n", __func__, debug_value);
		if ((debug_value & DMA_TXERR_FLUSH_FAIL) && c->dir == DMA_MEM_TO_DEV)
			mtk_print_apdma_reg("DMA_TXERR_FLUSH_FAIL",c->dma_debug_buf);
	}
}

static int mtk_uart_apdma_slave_config(struct dma_chan *chan,
				   struct dma_slave_config *config)
{
	struct mtk_chan *c = to_mtk_uart_apdma_chan(chan);

	memcpy(&c->cfg, config, sizeof(*config));

	return 0;
}

static void mtk_uart_apdma_synchronize(struct dma_chan *chan)
{
	unsigned long flags;
	struct mtk_chan *c = NULL;
	LIST_HEAD(head);

	if (!chan)
		return;

	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return;

	synchronize_irq(c->irq);

	spin_lock_irqsave(&c->vc.lock, flags);
	vchan_get_all_descriptors(&c->vc, &head);
	spin_unlock_irqrestore(&c->vc.lock, flags);

	vchan_dma_desc_free_list(&c->vc, &head);

	if (atomic_read(&c->term_err)) {
		pr_info("[%s]: Terminate error detected! err[%d] irq[%d] dbg[0x%x]\n",
				__func__, atomic_read(&c->term_err), c->irq, c->term_dbg);
		atomic_set(&c->term_err, 0);
		c->term_dbg = 0;
	}
}

static int mtk_uart_apdma_terminate_all(struct dma_chan *chan)
{
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	struct mtk_uart_apdmadev *mtkd = NULL;
#endif
	struct mtk_chan *c = NULL;
	u32 status;
	unsigned long flags;
	int ret;
	bool state;

	if (!chan)
		return -EINVAL;

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	mtkd = to_mtk_uart_apdma_dev(chan->device);
	if (!mtkd)
		return -EINVAL;
#endif
	c = to_mtk_uart_apdma_chan(chan);
	if (!c)
		return -EINVAL;

	atomic_set(&c->term_err, 0);
	c->term_dbg = 0;
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (mtkd->support_hub && (mtkd->support_wakeup) && c->is_hub_port) {
		spin_lock_irqsave(&g_dma_clk_lock, flags);
		if (atomic_read(&dma_clk_count) <= 0) {
			atomic_or(1 << 0, &c->term_err);
			spin_unlock_irqrestore(&g_dma_clk_lock, flags);
			return 0;
		}
	}
#endif
	if (mtk_uart_apdma_read(c, VFF_INT_BUF_SIZE)) {
		mtk_uart_apdma_write(c, VFF_FLUSH, VFF_FLUSH_B);
		ret = readx_poll_timeout_atomic(readl, c->base + VFF_FLUSH,
				  status, status != VFF_FLUSH_B, 10, 100);
		if (ret)
			atomic_or(1 << 1, &c->term_err);
		/*
		 * DMA hardware will generate a interrupt immediately
		 * once flush done, so we need to wait the interrupt to be
		 * handled before free resources.
		 */
		state = true;
		while (state)
			irq_get_irqchip_state(c->irq,
				IRQCHIP_STATE_PENDING, &state);
		state = true;
		while (state)
			irq_get_irqchip_state(c->irq,
				IRQCHIP_STATE_ACTIVE, &state);
	}

	/*
	 * Stop need 3 steps.
	 * 1. set stop to 1
	 * 2. wait en to 0
	 * 3. set stop as 0
	 */
	mtk_uart_apdma_write(c, VFF_STOP, VFF_STOP_B);
	ret = readx_poll_timeout_atomic(readl, c->base + VFF_EN,
			  status, !status, 10, 100);
	if (ret) {
		atomic_or(1 << 2, &c->term_err);
		c->term_dbg = mtk_uart_apdma_read(c, VFF_DEBUG_STATUS);
	}

	mtk_uart_apdma_write(c, VFF_STOP, VFF_STOP_CLR_B);
	mtk_uart_apdma_write(c, VFF_INT_EN, VFF_INT_EN_CLR_B);

	if (c->dir == DMA_DEV_TO_MEM)
		mtk_uart_apdma_write(c, VFF_INT_FLAG, VFF_RX_INT_CLR_B);
	else if (c->dir == DMA_MEM_TO_DEV)
		mtk_uart_apdma_write(c, VFF_INT_FLAG, VFF_TX_INT_CLR_B);

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	if (mtkd->support_hub && (mtkd->support_wakeup) && c->is_hub_port)
		spin_unlock_irqrestore(&g_dma_clk_lock, flags);
#endif
	return 0;
}

/**
 * mtk_uart_apdma_device_pause - Pause DMA transfer for the specified channel
 * @chan: DMA channel
 *
 * This function is required to be registered as a callback for the 8250
 * architecture. Without registering both pause and resume callbacks,
 * the 8250 architecture will fail when requesting DMA.
 *
 * Return: Always returns 0 as pause operation is not actually implemented
 */
static int mtk_uart_apdma_device_pause(struct dma_chan *chan)
{
	return 0;
}

static void mtk_uart_apdma_free(struct mtk_uart_apdmadev *mtkd)
{
	while (!list_empty(&mtkd->ddev.channels)) {
		struct mtk_chan *c = list_first_entry(&mtkd->ddev.channels,
			struct mtk_chan, vc.chan.device_node);

		list_del(&c->vc.chan.device_node);
		tasklet_kill(&c->vc.task);
	}
}

static const struct mtk_uart_apdmacomp mt6779_comp = {
	.addr_bits = 34
};

static const struct mtk_uart_apdmacomp mt6985_comp = {
	.addr_bits = 35
};

static const struct of_device_id mtk_uart_apdma_match[] = {
	{ .compatible = "mediatek,mt6577-uart-dma", .data = NULL},
	{ .compatible = "mediatek,mt2712-uart-dma", .data = NULL},
	{ .compatible = "mediatek,mt6779-uart-dma", .data = &mt6779_comp},
	{ .compatible = "mediatek,mt6985-uart-dma", .data = &mt6985_comp},
	{ /* sentinel */ },
};
MODULE_DEVICE_TABLE(of, mtk_uart_apdma_match);

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
static void mtk_uart_apdma_parse_peri(struct platform_device *pdev)
{
		void __iomem *peri_remap_apdma = NULL;
		u32 peri_apdma_base = 0, peri_apdma_mask = 0, peri_apdma_val = 0;
		u32 index = 0;

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-regs", 0, &peri_apdma_base);
		if (index) {
			pr_notice("[%s] get peri_addr fail\n", __func__);
			return;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-regs", 1, &peri_apdma_mask);
		if (index) {
			pr_notice("[%s] get peri_addr fail\n", __func__);
			return;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-regs", 2, &peri_apdma_val);
		if (index) {
			pr_notice("[%s] get peri_addr fail\n", __func__);
			return;
		}

		peri_remap_apdma = ioremap(peri_apdma_base, 0x10);
		if (!peri_remap_apdma) {
			pr_notice("[%s] peri_remap_addr(%x) ioremap fail\n",
					__func__, peri_apdma_base);

				return;
		}

		writel(((readl(peri_remap_apdma) & (~peri_apdma_mask)) | peri_apdma_val),
			(void *)peri_remap_apdma);

		dev_info(&pdev->dev, "apdma clock protection:0x%x=0x%x",
			peri_apdma_base, readl(peri_remap_apdma));

}

#endif

static int mtk_uart_apdma_probe(struct platform_device *pdev)
{
	struct device_node *np = pdev->dev.of_node;
	struct mtk_uart_apdmadev *mtkd;
	int rc;
	struct mtk_chan *c;
	u32 i;
	const struct mtk_uart_apdmacomp *comp;

	mtkd = devm_kzalloc(&pdev->dev, sizeof(*mtkd), GFP_KERNEL);
	if (!mtkd)
		return -ENOMEM;

#if !IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
	mtkd->clk = devm_clk_get(&pdev->dev, NULL);
	if (IS_ERR(mtkd->clk)) {
		dev_err(&pdev->dev, "No clock specified\n");
		rc = PTR_ERR(mtkd->clk);
		return rc;
	}
#endif

	comp = of_device_get_match_data(&pdev->dev);
	if (!comp) {
		/*In order to compatiable with legacy device tree file*/
		dev_info(&pdev->dev,
			"No compatiable, using DTS configration\n");

		if (of_property_read_bool(pdev->dev.of_node,
				"mediatek,dma-33bits"))
			mtkd->support_bits = 33;
		else
			mtkd->support_bits = 32;
	} else
		mtkd->support_bits = comp->addr_bits;

	dev_info(&pdev->dev,
			"DMA address bits: %d\n",  mtkd->support_bits);
	rc = dma_set_mask_and_coherent(&pdev->dev,
			DMA_BIT_MASK(mtkd->support_bits));
	if (rc)
		return rc;

	dma_cap_set(DMA_SLAVE, mtkd->ddev.cap_mask);
	mtkd->ddev.device_alloc_chan_resources =
				mtk_uart_apdma_alloc_chan_resources;
	mtkd->ddev.device_free_chan_resources =
				mtk_uart_apdma_free_chan_resources;
	mtkd->ddev.device_tx_status = mtk_uart_apdma_tx_status;
	mtkd->ddev.device_issue_pending = mtk_uart_apdma_issue_pending;
	mtkd->ddev.device_prep_slave_sg = mtk_uart_apdma_prep_slave_sg;
	mtkd->ddev.device_config = mtk_uart_apdma_slave_config;
	mtkd->ddev.device_pause = mtk_uart_apdma_device_pause;
	mtkd->ddev.device_terminate_all = mtk_uart_apdma_terminate_all;
	mtkd->ddev.device_synchronize = mtk_uart_apdma_synchronize;
	mtkd->ddev.src_addr_widths = BIT(DMA_SLAVE_BUSWIDTH_1_BYTE);
	mtkd->ddev.dst_addr_widths = BIT(DMA_SLAVE_BUSWIDTH_1_BYTE);
	mtkd->ddev.directions = BIT(DMA_DEV_TO_MEM) | BIT(DMA_MEM_TO_DEV);
	mtkd->ddev.residue_granularity = DMA_RESIDUE_GRANULARITY_SEGMENT;
	mtkd->ddev.dev = &pdev->dev;
	INIT_LIST_HEAD(&mtkd->ddev.channels);

	mtkd->dma_requests = MTK_UART_APDMA_NR_VCHANS;
	if (of_property_read_u32(np, "dma-requests", &mtkd->dma_requests)) {
		dev_info(&pdev->dev,
			 "Using %u as missing dma-requests property\n",
			 MTK_UART_APDMA_NR_VCHANS);
	}

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	mtkd->support_hub = 0;
	mtkd->support_wakeup = 0;
	hub_dma_tx_chan = NULL;
	hub_dma_rx_chan = NULL;

	if (of_property_read_u32(np, "support-hub", &mtkd->support_hub)) {
		mtkd->support_hub = 0;
		dev_info(&pdev->dev,
			 "Using %u as missing support-hub property\n",
			 mtkd->support_hub);
	}

	if (mtkd->support_hub) {
		if (of_property_read_u32(np, "wakeup-irq-support", &mtkd->support_wakeup)) {
			dev_info(&pdev->dev,
				"Using %u as missing swakeup_irq_support property\n", mtkd->support_wakeup);
		}

		if (of_property_read_u32_index(pdev->dev.of_node,
			"peri-axi-dbg", 0, &peri_0_axi_dbg))
			pr_notice("[%s] get peri-axi-dbg fail\n", __func__);

		if (!mtkd->support_wakeup) {
			clk_count = 0;
			if (!clk_prepare_enable(mtkd->clk))
				clk_count++;
			pr_info("[%s]: support_hub[0x%x], clk_count[%d]\n", __func__,
			mtkd->support_hub , clk_count);
		} else {
			g_dma_clk = mtkd->clk;
			atomic_set(&dma_clk_count, 0);
			mutex_init(&g_dma_clk_mutex);
		}
		atomic_set(&tx_res_status, 0);
		atomic_set(&rx_res_status, 1);
		mtk_uart_apdma_parse_peri(pdev);
	}
#else
	dev_info(&pdev->dev, "CONFIG_MTK_UARTHUB is disabled.\n");
#endif

	for (i = 0; i < mtkd->dma_requests; i++) {
		c = devm_kzalloc(mtkd->ddev.dev, sizeof(*c), GFP_KERNEL);
		if (!c) {
			rc = -ENODEV;
			goto err_no_dma;
		}

		c->base = devm_platform_ioremap_resource(pdev, i);
		if (IS_ERR(c->base)) {
			rc = PTR_ERR(c->base);
			goto err_no_dma;
		}
		c->vc.desc_free = mtk_uart_apdma_desc_free;
		vchan_init(&c->vc, &mtkd->ddev);
		spin_lock_init(&c->dma_lock);

		rc = platform_get_irq(pdev, i);
		if (rc < 0) {
			dev_err(&pdev->dev, "failed to get IRQ[%d]\n", i);
			goto err_no_dma;
		}
		c->irq = rc;
		c->rec_idx = 0;
		c->cur_rec_idx = 0;
		c->term_dbg = 0;
		c->rx_chan_retry = 0;
		atomic_set(&c->rxdma_state, 0);
		atomic_set(&c->txdma_state, 0);
		atomic_set(&c->apdma_status, 0);
		atomic_set(&c->term_err, 0);
	#if IS_ENABLED(CONFIG_MTK_UARTHUB)
		c->is_hub_port = mtkd->support_hub & (1 << i);
		if (c->is_hub_port) {
			pr_info("c->is_hub_port is %d\n", c->is_hub_port);
			if (!hub_dma_tx_chan) {
				hub_dma_tx_chan = c;
				continue;
			}
			if (!hub_dma_rx_chan)
				hub_dma_rx_chan = c;
		}
	#endif
	}

	rc = dma_async_device_register(&mtkd->ddev);
	if (rc)
		goto err_no_dma;

	platform_set_drvdata(pdev, mtkd);

	/* Device-tree DMA controller registration */
	rc = of_dma_controller_register(np, of_dma_xlate_by_chan_id, mtkd);
	if (rc)
		goto dma_remove;

	return rc;

dma_remove:
	dma_async_device_unregister(&mtkd->ddev);
err_no_dma:
	mtk_uart_apdma_free(mtkd);
	return rc;
}

static void mtk_uart_apdma_remove(struct platform_device *pdev)
{
	struct mtk_uart_apdmadev *mtkd = platform_get_drvdata(pdev);

	of_dma_controller_free(pdev->dev.of_node);

	mtk_uart_apdma_free(mtkd);

	dma_async_device_unregister(&mtkd->ddev);

	pm_runtime_disable(&pdev->dev);
}

#ifdef CONFIG_PM_SLEEP
static int mtk_uart_apdma_suspend(struct device *dev)
{
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	struct mtk_uart_apdmadev *mtkd = dev_get_drvdata(dev);
	if (mtkd->support_hub) {
		pr_info("[%s]: support_hub:%d, skip suspend\n", __func__, mtkd->support_hub);
		return 0;
	}
#endif

	return 0;
}

static int mtk_uart_apdma_resume(struct device *dev)
{
	int ret = 0;
#if IS_ENABLED(CONFIG_MTK_UARTHUB)
	struct mtk_uart_apdmadev *mtkd = dev_get_drvdata(dev);
	if (mtkd->support_hub && (mtkd->support_wakeup)) {
		pr_info("[%s]: support_hub:%d,\n", __func__, mtkd->support_hub);
		return 0;
	} else if(mtkd->support_hub) {
		if (clk_count >= 1)
			return 0;
		else
			clk_count++;
	}
#endif

	return ret;
}
#endif /* CONFIG_PM_SLEEP */

static const struct dev_pm_ops mtk_uart_apdma_pm_ops = {
	SET_SYSTEM_SLEEP_PM_OPS(mtk_uart_apdma_suspend, mtk_uart_apdma_resume)
};

static struct platform_driver mtk_uart_apdma_driver = {
	.probe	= mtk_uart_apdma_probe,
	.remove	= mtk_uart_apdma_remove,
	.driver = {
		.name		= KBUILD_MODNAME,
		.pm		= &mtk_uart_apdma_pm_ops,
		.of_match_table = of_match_ptr(mtk_uart_apdma_match),
	},
};

module_platform_driver(mtk_uart_apdma_driver);

MODULE_DESCRIPTION("MediaTek UART APDMA Controller Driver");
MODULE_AUTHOR("Long Cheng <long.cheng@mediatek.com>");
MODULE_LICENSE("GPL v2");
