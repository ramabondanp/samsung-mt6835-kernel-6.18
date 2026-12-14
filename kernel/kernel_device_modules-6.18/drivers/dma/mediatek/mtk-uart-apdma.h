/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 Mediatek Inc.
 */

#ifndef MTK_UART_APDMA_H
#define MTK_UART_APDMA_H

#include <linux/atomic.h>
#include <linux/clk.h>
#include <linux/dma-mapping.h>
#include <linux/dmaengine.h>
#include <linux/io.h>
#include <linux/sched.h>
#include <linux/spinlock.h>
#include <linux/types.h>
#include "virt-dma.h"

/* Below are the BIT definitions related to APDMA registers. */
#define VFF_EN_B                     BIT(0)
#define VFF_STOP_B                   BIT(0)
#define VFF_FLUSH_B                  BIT(0)
/* rx valid size >=  vff thre */
#define VFF_RX_INT_EN_B              (BIT(0) | BIT(1))
/* tx left size >= vff thre */
#define VFF_TX_INT_EN_B              BIT(0)
#define VFF_WARM_RST_B               BIT(0)
#define VFF_RX_INT_CLR_B             3
#define VFF_TX_INT_CLR_B             0
#define VFF_STOP_CLR_B               0
#define VFF_EN_CLR_B                 0
#define VFF_INT_EN_CLR_B             0
#define VFF_4G_SUPPORT_CLR_B         0
#define VFF_ORI_ADDR_BITS_NUM        32
#define VFF_RX_FLOWCTL_THRE_SIZE     0xc0
#define VFF_RX_TRANS_FINISH_MASK     0x7F  /*bit 0~7*/
#define DBG_STAT_WD_ACT              BIT(5)

/* Below are the configuration settings related to APDMA HW. */
/*
 * interrupt trigger level for tx
 * if threshold is n, no polling is required to start tx.
 * otherwise need polling VFF_FLUSH.
 */
#define VFF_TX_THRE(n)               (n)
/* interrupt trigger level for rx */
#define VFF_RX_THRE(n)               ((n) / 16)
#define VFF_RING_SIZE                0xffff
/* invert this bit when wrap ring head again */
#define VFF_RING_WRAP                0x10000
/* The default number of virtual channel */
#define MTK_UART_APDMA_NR_VCHANS     8

/* Below are the offset values of the APDMA registers. */
#define VFF_INT_FLAG                 0x00
#define VFF_INT_EN                   0x04
#define VFF_EN                       0x08
#define VFF_RST                      0x0c
#define VFF_STOP                     0x10
#define VFF_FLUSH                    0x14
#define VFF_ADDR                     0x1c
#define VFF_LEN                      0x24
#define VFF_THRE                     0x28
#define VFF_WPT                      0x2c
#define VFF_RPT                      0x30
#define VFF_RX_FLOWCTL_THRE          0x34
#define VFF_INT_BUF_SIZE             0x38
/* TX: the buffer size HW can read. RX: the buffer size SW can read. */
#define VFF_VALID_SIZE               0x3c
/* TX: the buffer size SW can write. RX: the buffer size HW can write. */
#define VFF_LEFT_SIZE                0x40
#define VFF_DEBUG_STATUS             0x50
#define VFF_4G_SUPPORT               0x54

/* Below are the configuration settings related to APDMA sofware flow. */
#define UART_RECORD_COUNT            10
#define DMA_MAX_POLLING_CNT          5000
#define MAX_POLLING_RX_T             3500000
#define MAX_RETRY_RX_CNT             10000
#define MAX_FLUSH_CNT                51250
#define UART_RECORD_MAXLEN           4096
#define UART_RX_DUMP_MAXLEN          4000
#define UART_TX_DUMP_MAXLEN          1000
#define UART_TX_DUMP_MINLEN          1
#define CONFIG_UART_DMA_DATA_RECORD
#define MAX_POLL_CNT_RX              200
#define MAX_POLL_CNT_RX_D            1500
#define MAX_POLL_CNT_TX              900
#define MAX_GLOBAL_VD_COUNT          5
#define VFF_POLL_INTERVAL            100
#define VFF_POLL_TIMEOUT             4000
#define IBUF_POLL_INTERVAL           10
#define IBUF_POLL_TIMEOUT            100
#define DMA_TX_POLLING_CNT           200
/* dma debug buf size*/
#define DMA_LOG_BUF_SIZE             20

/*apdma flush flag*/
enum apdma_flush_flag {
	DMA_NEED_TERMINATE,
	DMA_ONLY_FLUSH_BUFFER,
};

/*apdma tx status*/
enum apdma_tx_status {
	DMA_TX_DONE,
	DMA_TX_RUNIMG,
};

struct uart_info {
	u32 wpt_reg;
	u32 rpt_reg;
	u32 trans_len;
	unsigned long long trans_time;
	unsigned long long trans_duration_time;
	unsigned long long complete_time;
	unsigned char rec_buf[UART_RECORD_MAXLEN];
	u32 copy_wpt_reg;
	u32 vff_dbg_reg;
	u32 irq_cur_cpu;
	pid_t irq_cur_pid;
	char irq_cur_comm[16]; /* task command name from sched.h */
	int poll_cnt_rx;
	u32 wpt_reg_a;
	u32 rpt_reg_a;
	u32 trans_len_a;
	u32 vff_dbg_reg_a;
	u32 new_vff_dbg;
};

struct mtk_uart_apdmacomp {
	u32 addr_bits;
};
struct mtk_uart_apdmadev {
	struct dma_device ddev;
	struct clk *clk;
	u32 support_bits;
	u32 dma_requests;
	u32 support_hub;
	u32 support_wakeup;
};

struct mtk_uart_apdma_desc {
	struct virt_dma_desc vd;

	dma_addr_t addr;
	u32 avail_len;
	bool is_global_vd;
	bool is_using;
};

struct mtk_chan {
	struct virt_dma_chan vc;
	struct dma_slave_config	cfg;
	struct mtk_uart_apdma_desc *desc;
	struct mtk_uart_apdma_desc c_desc[MAX_GLOBAL_VD_COUNT];
	enum dma_transfer_direction dir;

	void __iomem *base;
	u32 irq;
	u32 is_hub_port;
	int chan_desc_count;
	spinlock_t dma_lock;
	atomic_t rxdma_state;
	u32 chan_debug_value;

	u32 irq_wg;
	u32 rx_status;
	u32 rec_idx;
	u32 cur_rpt;
	unsigned long long rec_total;
	u32 start_record_wpt;
	u32 start_record_rpt;
	u32 start_int_flag;
	u32 start_int_en;
	u32 start_en;
	u32 start_int_buf_size;
	unsigned long long start_record_time;
	u32 peri_dbg;
	u32 start_debug_states;
	u32 start_vff_thre;
	u32 start_flush;
	u32 start_addr;
	u32 start_stop;
	u32 start_valid_size;
	u32 cur_rec_idx;
	struct uart_info rec_info[UART_RECORD_COUNT];
	u32 dma_debug_buf[DMA_LOG_BUF_SIZE];
	int rx_chan_retry;
	atomic_t apdma_status;
	atomic_t txdma_state;
	atomic_t term_err;
	u32 term_dbg;
	u32 dma_dbg_info[VFF_REG_NUM];
	atomic_t is_parse_dbg;
	u32 dma_log_parse_en;
	u32 tmo_cnt;
	u32 tmo;
	u32 rec_cnt;
	unsigned long dma_tx_err;
	unsigned long dma_rx_err;
	struct dma_irq_item irq_item[DMA_IRQ_ERR_MAX];
};

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
#define KERNEL_mtk_save_uart_apdma_reg    mtk_save_uart_apdma_reg
#define KERNEL_mtk_uart_apdma_data_dump   mtk_uart_apdma_data_dump
#define KERNEL_mtk_uart_rx_setting   mtk_uart_rx_setting
#define KERNEL_mtk_uart_apdma_record_dbg mtk_uart_apdma_record_dbg
#define KERNEL_mtk_uart_get_apdma_rpt	mtk_uart_get_apdma_rpt
#define KERNEL_mtk_uart_set_tx_res_status	mtk_uart_set_tx_res_status
#define KERNEL_mtk_uart_get_tx_res_status	mtk_uart_get_tx_res_status
#define KERNEL_mtk_uart_set_rx_res_status	mtk_uart_set_rx_res_status
#define KERNEL_mtk_uart_get_rx_res_status	mtk_uart_get_rx_res_status
#define KERNEL_mtk_uart_apdma_polling_rx_finish mtk_uart_apdma_polling_rx_finish
#define KERNEL_mtk_uart_set_apdma_clk  mtk_uart_set_apdma_clk
#define KERNEL_mtk_uart_set_apdma_rx_irq  mtk_uart_set_apdma_rx_irq
#define KERNEL_mtk_uart_get_apdma_rx_state  mtk_uart_get_apdma_rx_state
#define KERNEL_mtk_uart_set_apdma_rx_state  mtk_uart_set_apdma_rx_state
#define KERNEL_mtk_uart_apdma_enable_vff  mtk_uart_apdma_enable_vff
#define KERNEL_mtk_uart_get_apdma_handler_state  mtk_uart_get_apdma_handler_state
#define KERNEL_mtk_uart_apdma_polling_tx_finish  mtk_uart_apdma_polling_tx_finish
#define KERNEL_mtk_uart_apdma_debug_dump mtk_uart_apdma_debug_dump
#endif

#define KERNEL_mtk_uart_apdma_start_record  mtk_uart_apdma_start_record
#define KERNEL_mtk_uart_apdma_end_record mtk_uart_apdma_end_record
#define KERNEL_mtk_uart_apdma_init_dbg_sta mtk_uart_apdma_init_dbg_sta
#define KERNEL_mtk_uart_apdma_get_trx_err_sta mtk_uart_apdma_get_trx_err_sta
#define KERNEL_mtk_uart_apdma_get_ctrl_bits mtk_uart_apdma_get_ctrl_bits
#define KERNEL_mtk_uart_apdma_is_parse_dbg mtk_uart_apdma_is_parse_dbg

/* Eeport Symbols */
void mtk_save_uart_apdma_reg(struct dma_chan *chan, unsigned int *reg_buf);
void mtk_uart_apdma_data_dump(struct dma_chan *chan);
void mtk_uart_rx_setting(struct dma_chan *chan, int copied, int total);
void mtk_uart_apdma_start_record(struct dma_chan *chan);
void mtk_uart_apdma_record_dbg(int record);
void mtk_uart_apdma_end_record(struct dma_chan *chan);
void mtk_uart_get_apdma_rpt(struct dma_chan *chan, unsigned int *rpt);
void mtk_uart_set_tx_res_status(int status);
int mtk_uart_get_tx_res_status(void);
void mtk_uart_set_rx_res_status(int status);
int mtk_uart_get_rx_res_status(void);
void mtk_uart_apdma_polling_rx_finish(void);
void mtk_uart_set_apdma_clk (bool enable);
void mtk_uart_set_apdma_rx_irq (bool enable);
int mtk_uart_get_apdma_rx_state (void);
void mtk_uart_set_apdma_rx_state (bool enable);
void mtk_uart_apdma_enable_vff(bool enable);
bool mtk_uart_get_apdma_handler_state(void);
int mtk_uart_apdma_polling_tx_finish(void);
void mtk_uart_apdma_debug_dump(const char *debug_string);

void mtk_uart_apdma_init_dbg_sta(struct dma_chan *chan, u32 en, u32 tmo_cnt, u32 tmo);
unsigned long mtk_uart_apdma_get_trx_err_sta(struct dma_chan *chan, u32 dir);
u32 *mtk_uart_apdma_get_ctrl_bits(struct dma_chan *chan, unsigned long *control);
int mtk_uart_apdma_is_parse_dbg(struct dma_chan *chan);

#endif /* MTK_UART_APDMA_H */
