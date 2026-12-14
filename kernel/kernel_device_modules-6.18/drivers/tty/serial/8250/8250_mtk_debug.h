/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 Mediatek Inc.
 */

#ifndef MTK_8250_DEBUG_H
#define MTK_8250_DEBUG_H
#include "mtk-uart-apdma-debug.h"
#include "8250_mtk.h"

struct uart_err_log_info {
	const char *name;
	u32 mod_id;
	u32 next_mod_id;
};

enum uart_log_id {
	log_apuart_tx_cnt_err,
	log_apdma_tx_irq_pending,
	log_apdma_tx_irq_thread_pending,
	log_apmda_tx_flush_err,
	log_apdma_tx_exit_err,
	log_apdma_tx_tmo_err,
	log_apuart_rx_no_event,
	log_apdma_rx_irq_err,
	log_apdma_rx_irq_pending,
	log_apdma_rx_irq_thread_pending,
	log_apdma_rx_polling_err,
	log_apdma_rx_exit_err,
	log_apdma_rx_retry_err,
	log_apuart_det_xoff,
	log_apuart_frame_err,
	log_apdma_no_set_tx_request,
	log_tty_wq_blocked_by_sys,
	log_tty_wq_blocked_by_user,
	log_apuart_debug_reg_warn,
	log_apuart_dma_map_fail,
	log_apuart_dma_ebusy,
	log_apuart_rx_thd_exit,
	log_apuart_rx_copy_fail,
	log_apdma_record_fail,
	log_max_id,
};

enum uart_dbg_type {
	PCLK_TX_REMAIN,
	PCLK_RX_REMAIN,
	BCLK_TX_REMAIN,
	DMA_TX_TOTAL_CNT,
	DMA_RX_TOTAL_CNT,
	XOFF_DETECTED,
	HWFIFO_LIMIT,
	VFIFO_LIMIT,
	UART_DEBUG_MAX,
};

/* trx debug err type */
enum uart_debug_info {
	TRX_DEFAULT_VALUE,
	TX_RUNTING_STATUS_ERR,
	TX_DMA_MAP_ERR,
	TX_DMA_EBUSY,
	RX_THD_EXIT,
	RX_COPY_ERR,
	RX_DMA_SIZE_ERR,
	RX_POS_SIZE_ERR,
	RX_DMA_BUF_ERR,
	RX_DMA_PARTIAL_WARNING1,
	RX_DMA_PARTIAL_WARNING2,
	DEBUG_INFO_MAX = 31,
};

const char *uart_dbg_name[] = {
	[PCLK_TX_REMAIN] = "tx_remain in pclk domain",
	[PCLK_RX_REMAIN] = "rx_remain in pclk domain",
	[BCLK_TX_REMAIN] = "tx_remain in bclk domain",
	[DMA_TX_TOTAL_CNT] = "tx_total_cnt in dma mode",
	[DMA_RX_TOTAL_CNT] = "rx_total_cnt in dma mode",
	[XOFF_DETECTED] = "xoff is received",
	[HWFIFO_LIMIT] = "data reaches the upper limit of rx fifo",
	[VFIFO_LIMIT] = "rx fifo full or dma fifo full",
	[UART_DEBUG_MAX] =  "uart debug define max value",
};

enum bou_mod_id {
	mod_bt_drv,
	mod_uarthub,
	mod_uart,
	mod_max,
};

const char *lst_mod_name[] = {
	[mod_bt_drv] = "bt_drv",
	[mod_uarthub] = "uarthub",
	[mod_uart] = "ap_uart",
};

#define TTY_WORK_STA_MAX	(4)
const char *work_status[TTY_WORK_STA_MAX] = {
	"WORK NOT IN QUEUE",
	"WORK PENDING IN QUEUE",
	"WORK IS RUNNING",
	"WORK IS PENDING AND RUNNING",
};

struct uart_err_log_info lst_uart_log_info[log_max_id] = {
	[log_apuart_tx_cnt_err] = {
		"APUART_TX_TMO", mod_uart, mod_uart },
	[log_apdma_tx_irq_pending] = {
		"APDMA TXIRQ PENDING", mod_uart, mod_uart },
	[log_apdma_tx_irq_thread_pending] = {
		"APDMA TXIRQ_THD PENDING", mod_uart, mod_uart },
	[log_apmda_tx_flush_err] = {
		"APDMA FLUSH TMO", mod_uart, mod_uart },
	[log_apdma_tx_exit_err] = {
		"APDMA EXIT IN TX FLOW", mod_uart, mod_uart },
	[log_apdma_tx_tmo_err] = {
		"APDMA TX TMO", mod_uart, mod_uart },
	[log_apuart_rx_no_event] = {
		"NO_RX_EVT_FROM_UARTHUB", mod_uart, mod_uarthub },
	[log_apdma_rx_irq_err] = {
		"APDMA RX_IRQ ERR", mod_uart, mod_uart },
	[log_apdma_rx_irq_pending] = {
		"APDMA RXIRQ PENDING", mod_uart, mod_uart },
	[log_apdma_rx_irq_thread_pending] = {
		"APDMA RXIRQ_THD PENDING", mod_uart, mod_uart },
	[log_apdma_rx_polling_err] = {
		"APDMA_RX_POLLING_TMO", mod_uart, mod_uart },
	[log_apdma_rx_exit_err] = {
		"APDMA EXIT IN RX FLOW", mod_uart, mod_uart },
	[log_apdma_rx_retry_err] = {
		"APDMA RX RETRY FAIL", mod_uart, mod_uart },
	[log_apuart_det_xoff] = {
		"APUART_DET_XOFF", mod_uart, mod_uarthub },
	[log_apuart_frame_err] = {
		"APUART_FRAME_ERR", mod_uart, mod_uarthub },
	[log_apdma_no_set_tx_request] = {
		"TX_WITHOUT_SET_TX_REQ", mod_uart, mod_bt_drv },
	[log_tty_wq_blocked_by_sys] = {
		"TTY WQ IS BLOCKD BY SYS PERFORMANCE", mod_uart, mod_uart },
	[log_tty_wq_blocked_by_user] = {
		"TTY WQ IS BLOCKD BY USER", mod_uart, mod_bt_drv },
	[log_apuart_debug_reg_warn] = {
		"APUART DBG WARNING", mod_uart, mod_uart },
	[log_apuart_dma_map_fail] = {
		"APUART DMA MAP FAIL", mod_uart, mod_uart },
	[log_apuart_dma_ebusy] = {
		"APUART DMA EBUSY", mod_uart, mod_uart },
	[log_apuart_rx_thd_exit] = {
		"APUART RX THD EXIT", mod_uart, mod_uart },
	[log_apuart_rx_copy_fail] = {
		"APUART RX COPY FAIL", mod_uart, mod_uart },
	[log_apdma_record_fail] = {
		"APDMA LOG REC FAIL", mod_uart, mod_uart },
};

struct err_info {
	unsigned long err_sta;
	int is_err;
	int event;
};

struct err_extra_sta {
	u32 work_sta;
	u32 wq_sys;
	u32 wq_user;
	u32 tx_running;
	u32 xoff_dect;
	u32 xoff_cnt;
	u32 frame_err;
	int tx_change;
	int rx_change;
};

struct err_info uart_dma_err_table[] = {
	{ DMA_TXERR_TO, 1, log_apdma_tx_tmo_err },
	{ DMA_TXERR_IRQ_PENDING, 1, log_apdma_tx_irq_pending },
	{ DMA_TXERR_THD_PENDING, 1, log_apdma_tx_irq_thread_pending },
	{ DMA_TXERR_NOT_TX_REQUEST, 1, log_apdma_no_set_tx_request },
	{ DMA_TXERR_POLL_CNT, 1, log_apdma_tx_exit_err },
	{ DMA_TXERR_DESC_CNT, 1, log_apdma_tx_exit_err },
	{ DMA_TXERR_RESET_FAIL, 1, log_apdma_tx_exit_err },
	{ DMA_TXERR_ENABLE_FAIL, 1, log_apdma_tx_exit_err },
	{ DMA_TXERR_U_STATE, 1, log_apdma_tx_exit_err },
	{ DMA_TXERR_FLUSH_FAIL, 1, log_apmda_tx_flush_err },
	{ DMA_TXERR_KFIFO_OP_ERR, 0, log_apdma_record_fail },
	{ DMA_RXERR_IRQ_ERR, 1, log_apdma_rx_irq_err },
	{ DMA_RXERR_IRQ_PENDING, 1, log_apdma_rx_irq_pending },
	{ DMA_RXERR_THD_PENDING, 1, log_apdma_rx_irq_thread_pending },
	{ DMA_RXERR_NOE, 0, log_apuart_rx_no_event },
	{ DMA_RXERR_WQ, 1, log_tty_wq_blocked_by_sys },
	{ DMA_RXERR_D_STATE, 1, log_apdma_tx_exit_err },
	{ DMA_RX_ENABLE_FAIL, 1, log_apdma_rx_exit_err },
	{ DMA_RXERR_DESC_NULL, 1, log_apdma_rx_exit_err },
	{ DMA_RXERR_RETRY_FAIL, 1, log_apdma_rx_retry_err },
};

struct err_info uart_trx_err_table[] = {
	{ TX_DMA_MAP_ERR, 1, log_apuart_dma_map_fail },
	{ TX_DMA_EBUSY, 1, log_apuart_dma_ebusy },
	{ RX_THD_EXIT, 0, log_apuart_rx_thd_exit },
	{ RX_COPY_ERR, 1, log_apuart_rx_copy_fail },
};

#define DEBUG_LOG_ERROR_KEYWORD "BT_OVER_UART_LOG_ERROR"
#define DEBUG_TAG "uart_apdma_debug_tx_rx_count"
#define REC_TMO_NS  (1500000000ULL)

#define MTK8250_CAL_UART_BYCNT(_db_tmp1, _db_tmp2)                               \
	((((_db_tmp2) & 0x03) << 4) | (((_db_tmp1) >> 4) & 0x0F))

#define MTK8250_TX_BLOCKED(_tx_running, _tx_bycnt) \
	(((_tx_running) == 1) && ((_tx_bycnt) == 0))

#define UART_DUMP_LOG_INFO(_err, _log, _tag, fmt, ...)                         \
	do {                                                                   \
		int _mod_id, _next_mod_id;                                     \
		if ((_log) < 0 || (_log) > log_max_id)                                          \
			break;                                                 \
		_mod_id = lst_uart_log_info[(_log)].mod_id;                      \
		_next_mod_id = lst_uart_log_info[(_log)].next_mod_id;            \
		if (_mod_id < 0 || _mod_id >= mod_max)                         \
			break;                                                 \
		if (_next_mod_id < 0 || _next_mod_id >= mod_max)               \
			break;                                                 \
		pr_info("%s%s%s%s:%s/%s/%s/%s/" fmt "\n",                      \
			((_tag) == NULL ? "" : "["),                           \
			((_tag) == NULL ? "" : (_tag)),                        \
			((_tag) == NULL ? "" : "] "), DEBUG_LOG_ERROR_KEYWORD, \
			((_err) == 0 ? "warning" : "error"),                   \
			lst_uart_log_info[(_log)].name, lst_mod_name[_mod_id],   \
			lst_mod_name[_next_mod_id], ##__VA_ARGS__);            \
	} while (0)

#define UART_CTRL_DUMP_DBG(_dbg, _type, _db_size)                              \
	do {                                                                   \
		if ((_type) < 0 || (_type) >= (_db_size))                      \
			break;                                                 \
		if ((_dbg)[(_type)] == 0)                                        \
			break;                                                 \
		if ((_dbg)[(_type)] == XOFF_DETECTED)                             \
			UART_DUMP_LOG_INFO(1, log_apuart_det_xoff, DEBUG_TAG,  \
					"%s: xoff sta(xoff detected) :0x%x",                 \
					uart_dbg_name[(_type)],               \
					(_dbg)[(_type)]);                     \
		else                                                           \
			UART_DUMP_LOG_INFO(0, log_apuart_debug_reg_warn,       \
					DEBUG_TAG, "%s(cnt:0x%x)",          \
					uart_dbg_name[(_type)],               \
					(_dbg)[(_type)]);                     \
	} while (0)

#define UART_DUMP_DEBUG_INFO(_dbg, _db_size)                              \
	do {                                                                  \
		int _db_tye = PCLK_TX_REMAIN;                                     \
		while (_db_tye < UART_DEBUG_MAX) {                                \
			UART_CTRL_DUMP_DBG((_dbg), _db_tye, (_db_size));                  \
			_db_tye++;                                                    \
		}                                                           \
	} while (0)

#define FOR_EACH_APDMA_REG_CONTROL_BIT(_dbg, _control, _max_size, _dir)         \
	do {                                                                   \
		unsigned long _dma_reg_tye;                                              \
		const char *_prefix =                                          \
			((_dir) == DMA_MEM_TO_DEV) ? "TX" : "RX";                  \
		if (!(_dbg))                                                   \
			break;                                                     \
		for (_dma_reg_tye = 0; _dma_reg_tye < (_max_size); ++_dma_reg_tye) {                         \
			if (test_bit((_dma_reg_tye), &(_control))) {                         \
				UART_DUMP_LOG_INFO(0, log_apuart_debug_reg_warn,       \
						DEBUG_TAG, "%s[ %s]:0x%x",             \
						_prefix,                                  \
						GET_APDMA_DBG_NAME((enum vff_reg_idx)(_dma_reg_tye)),    \
						(_dbg)[_dma_reg_tye]);                              \
			}                                                          \
		}                                                              \
	} while (0)

#endif
