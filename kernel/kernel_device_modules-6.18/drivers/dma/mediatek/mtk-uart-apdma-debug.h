/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 Mediatek Inc.
 */

#ifndef MTK_UART_APDMA_DEBUG_H
#define MTK_UART_APDMA_DEBUG_H
#include <linux/bitops.h>

enum vff_reg_idx {
	VFF_WPT_IDX = 0,
	VFF_RPT_IDX,
	VFF_INT_FLAG_IDX,
	VFF_INT_EN_IDX,
	VFF_EN_IDX,
	VFF_INT_BUF_SIZE_IDX,
	VFF_DEBUG_STATUS_IDX,
	VFF_THRE_IDX,
	VFF_FLUSH_IDX,
	VFF_ADDR_IDX,
	VFF_STOP_IDX,
	VFF_VALID_SIZE_IDX,
	VFF_REG_NUM,
};

enum irq_status {
	IRQ_NORMAL,
	IRQ_ABNORMAL,
};

enum dma_irq_type {
	DMA_IRQ,
	DMA_IRQ_THD,
	DMA_IRQ_ERR,
	DMA_IRQ_ERR_MAX,
};

const char *vff_reg_name[VFF_REG_NUM] = {
	[VFF_WPT_IDX]         = "apdma write pointer",
	[VFF_RPT_IDX]         = "apdma read pointer",
	[VFF_INT_FLAG_IDX]    = "apdma int flag",
	[VFF_INT_EN_IDX]      = "apdma int enable",
	[VFF_EN_IDX]          = "apdma enable status",
	[VFF_INT_BUF_SIZE_IDX]= "apdma internal buffer size",
	[VFF_DEBUG_STATUS_IDX]= "apdma debug status",
	[VFF_THRE_IDX]        = "apdma vff threshold",
	[VFF_FLUSH_IDX]       = "apdma flush flag",
	[VFF_ADDR_IDX]        = "apdma vff address",
	[VFF_STOP_IDX]        = "apdma stop status",
	[VFF_VALID_SIZE_IDX]  = "apdma valid size",
};

/* dma debug info*/
enum uart_dma_debug_info {
	DMA_DEFAULT_VALUE,
	DMA_TXERR_TO,
	DMA_TXERR_IRQ_PENDING,
	DMA_TXERR_THD_PENDING,
	DMA_RXERR_IRQ_ERR,
	DMA_RXERR_IRQ_PENDING,
	DMA_RXERR_THD_PENDING,
	DMA_RXERR_NOE,
	DMA_RXERR_WQ,
	DMA_TXERR_NOT_TX_REQUEST,
	DMA_TXERR_POLL_CNT,
	DMA_TXERR_DESC_CNT,
	DMA_TXERR_RESET_FAIL,
	DMA_TXERR_ENABLE_FAIL,
	DMA_TXERR_U_STATE,
	DMA_TXERR_FLUSH_FAIL,
	DMA_TXERR_KFIFO_OP_ERR,
	DMA_RXERR_D_STATE,
	DMA_RX_ENABLE_FAIL,
	DMA_RXERR_DESC_NULL,
	DMA_RXERR_RETRY_FAIL,
	DMA_DEBUG_INFO_MAX = 31,
};

const char *exception_exit_tag[] = {
	[DMA_TXERR_NOT_TX_REQUEST]	= "[TX]NOT SET TX REQ",
	[DMA_TXERR_POLL_CNT]		= "[TX]POLLING APDMA STA FAIL",
	[DMA_TXERR_DESC_CNT]		= "[TX]CHAN_DESC_CNT NOT ENOUGH",
	[DMA_TXERR_RESET_FAIL]		= "[TX]APDMA TX RST FAIL",
	[DMA_TXERR_ENABLE_FAIL]		= "[TX]ENABLE APDMA VFF FAIL",
	[DMA_TXERR_U_STATE]		= "[TX]UART STATE NOT READY",
	[DMA_TXERR_FLUSH_FAIL]		= "[TX]POLLING TX FLUSH FAIL",
	[DMA_TXERR_KFIFO_OP_ERR]	= "[TX]KFIFO OPERATION ERROR",
	[DMA_RXERR_D_STATE]		= "[RX]UART DSTATE NOT READY",
	[DMA_RX_ENABLE_FAIL]		= "[RX]ENABLE APDMA VFF FAIL",
	[DMA_RXERR_DESC_NULL]		= "[RX]DESC IS NULL",
	[DMA_RXERR_RETRY_FAIL]		= "[RX]RETRY FAIL",
};

struct dma_irq_item {
	unsigned int  val;
	unsigned long long  ts;
	bool last_pending;
	unsigned int cnt;
};

#define APDMA_REC_TMO_NS  (1500000000ULL)

#define CHECK_RXIRQ_IS_PENDING(_int_en, _int_flag) \
	((_int_en) != 0x0 && (_int_flag) != 0x0)

#define CHECK_TXIRQ_IS_PENDING(_int_en, _int_flag) \
	((_int_en) == 0x0 && (_int_flag) != 0x0)

#define CHECK_RX_IRQ_IS_ERR(_int_en, _int_flag, _diff) \
	(((_int_en) != 0x0) && \
	((_int_flag) == 0x0) && \
	((_diff) != 0x0))

#define APDMA_EXIT_NAME(_bit) \
	(((_bit) < 0 || (_bit) >= ARRAY_SIZE(exception_exit_tag)) ? \
		"unknown name" : exception_exit_tag[(_bit)])

#define APDMA_TX_EXIT	(BIT(DMA_TXERR_TO) | BIT(DMA_TXERR_NOT_TX_REQUEST) \
	| BIT(DMA_TXERR_POLL_CNT) | BIT(DMA_TXERR_DESC_CNT) \
	| BIT(DMA_TXERR_ENABLE_FAIL) | BIT(DMA_TXERR_U_STATE) \
	| BIT(DMA_TXERR_FLUSH_FAIL))

#define APDMA_RX_EXIT    (BIT(DMA_RXERR_D_STATE) | BIT(DMA_RX_ENABLE_FAIL) \
	| BIT(DMA_RXERR_DESC_NULL) | BIT(DMA_RXERR_RETRY_FAIL))

#define APDMA_TRX_EXIT (APDMA_TX_EXIT | APDMA_RX_EXIT)
#define TX_EXITED(err_sta) (((err_sta) & (APDMA_TX_EXIT)) != 0)
#define RX_EXITED(err_sta) (((err_sta) & (APDMA_RX_EXIT)) != 0)
#define TRX_EXITED(err_sta) (((err_sta) & (APDMA_TRX_EXIT)) != 0)

#define GET_APDMA_DBG_NAME(_bit) \
	(((_bit) < 0 || (_bit) >= VFF_REG_NUM) \
		? "unknown name" : vff_reg_name[(_bit)])

#endif /* MTK_UART_APDMA_DEBUG_H */
