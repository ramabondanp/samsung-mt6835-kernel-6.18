/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 Mediatek Inc.
 */

#ifndef MTK_8250_MTK_H
#define MTK_8250_MTK_H
#include <linux/clk.h>
#include <linux/serial_8250.h>
#include <linux/dmaengine.h>
#include <linux/mutex.h>
#include <linux/mm.h>
#include <linux/workqueue.h>
#include <linux/atomic.h>
#include <linux/io.h>
#include <linux/sched.h>
#include <linux/tty.h>
#include <linux/types.h>
#include "8250_mtk_debug.h"
#include "../../../misc/mediatek/uarthub/common/uarthub_drv_export.h"

/* Below are the offset values of the APUART registers. */
#define MTK_UART_HIGHS               0x09	/* Highspeed register */
#define MTK_UART_SAMPLE_COUNT        0x0a	/* Sample count register */
#define MTK_UART_SAMPLE_POINT        0x0b	/* Sample point register */
#define MTK_UART_RATE_FIX            0x0d	/* UART Rate Fix Register */
#define MTK_UART_ESCAPE_DAT          0x10	/* Escape Character register */
#define MTK_UART_ESCAPE_EN           0x11	/* Escape Enable register */
#define MTK_UART_DMA_EN              0x13	/* DMA Enable register */
#define MTK_UART_RXTRI_AD            0x14	/* RX Trigger address */
#define MTK_UART_FRACDIV_L           0x15	/* Fractional divider LSB address */
#define MTK_UART_FRACDIV_M           0x16	/* Fractional divider MSB address */
#define MTK_UART_FCR_RD              0x17
#define MTK_UART_DEBUG0              0x18
#define MTK_UART_DEBUG1              0x19
#define MTK_UART_DEBUG2              0x1A
#define MTK_UART_DEBUG3              0x1B
#define MTK_UART_DEBUG4              0x1C
#define MTK_UART_DEBUG5              0x1D
#define MTK_UART_DEBUG6              0x1E
#define MTK_UART_DEBUG7              0x1F
#define MTK_UART_DEBUG8              0x20
#define MTK_UART_DLL                 0x24
#define MTK_UART_DLH                 0x25
#define MTK_UART_EFR                 0x26
#define MTK_UART_FEATURE_SEL         0x27
#define MTK_UART_XON1                0X28
#define MTK_UART_XOFF1               0X2A
#define MTK_UART_XON2                0X29
#define MTK_UART_XOFF2               0X2B
#define MTK_UART_USB_MODE            0x2C	/* USB mode */
#define MTK_UART_INB_WORD            0x30

/* Below are the BIT definitions related to APUART HW. */
#define MTK_UART_EFR_EN              0x10	/* Enable enhancement feature */
#define MTK_UART_EFR_RTS             0x40	/* Enable hardware rx flow control */
#define MTK_UART_EFR_CTS             0x80	/* Enable hardware tx flow control */
#define MTK_UART_EFR_NO_SW_FC        0x0	/* no sw flow control */
#define MTK_UART_EFR_XON1_XOFF1      0xa	/* XON1/XOFF1 as sw flow control */
#define MTK_UART_EFR_XON2_XOFF2      0x5	/* XON2/XOFF2 as sw flow control */
#define MTK_UART_EFR_SW_FC_MASK      0xf	/* Enable CTS Modem status interrupt */
#define MTK_UART_IER_XOFFI           0x20	/* Enable XOFF character interrupt */
#define MTK_UART_IER_RTSI            0x40	/* Enable RTS Modem status interrupt */
#define MTK_UART_IER_CTSI            0x80	/* Enable CTS Modem status interrupt */
#define MTK_UART_EFR_HW_FC           (MTK_UART_EFR_RTS | MTK_UART_EFR_CTS)
#define MTK_UART_DMA_EN_TX           0x2
#define MTK_UART_DMA_EN_RX           0x5
#define MTK_UART_DMA_TRX_EN          0x3
#define FIFO_TX_STATUS_MASK          0x1F
#define FIFO_TX_CNT_MASK             0x1F
#define UART_FCR_R_TRIG_MASK         0xC0
#define XOFF_STATUS_MASK             0x80

/* Below are the configuration settings related to APUART HW. */
#define MTK_UART_ESCAPE_CHAR         0xdb	/* Escape char added under sw fc */
#define MTK_UART_XOFF_CHAR           0X13	/* XOFF char added under sw fc */
#define MTK_UART_XON_CHAR            0X11	/* XON char added under sw fc */
#define MTK_UART_RX_SIZE             0x8000
#define MTK_UART_TX_TRIGGER          1
#define MTK_UART_RX_TRIGGER          MTK_UART_RX_SIZE
#define MTK_UART_FIFO_SIZE           0x20
#define RXTRIG_THRESHOLD             0x19
#if IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
#define MTK_UART_FPGA_CLK            10000000
#define MTK_UART_FPGA_BAUD           921600
#endif
#define MTK_UART_DEFAULT_BAUD        921600

/* Below are the configuration settings related to APUART sofware flow. */
#define MAX_POLLING_CNT              8
#define LOG_BUF_SIZE                 45
#define FIFO_POLLING_INTERVAL        5      /*us*/
#define FIFO_POLLING_COUNT           4
#define TTY_BUF_POLLING_INTERVAL     10     /*ms*/
#define TTY_BUF_POLLING_COUNT        10
#define DMA_RX_POLLING_CNT           100
#define UART_POLLING_RESUME_CNT      80
#define UART_DUMP_RECORE_NUM         10
#define UART_DUMP_BUF_LEN PAGE_SIZE
#define CONFIG_UART_DATA_RECORD
#define UART_POLLING_FAIL            20
#define RX_NOTIFY_THRESHOLD          2
#define RX_SIZE_SHIFT                10
#define RX_NOTIFY_MASK               0x3F
#define RX_NOTIFY_BASE               0x40
#define RX_NOTIFY_LIMT               0x40
#define RX_SIZE_SCALE                (1ULL << RX_SIZE_SHIFT)

#define UART_REG_READ(addr) \
	(*((u32 *)(addr)))

#define UART_REG_WRITE(addr, data) do {\
	writel(data, (void *)addr); \
	mb(); /* make sure register access in order */ \
} while (0)

#ifdef CONFIG_SERIAL_8250_DMA
enum dma_rx_status {
	DMA_RX_START = 0,
	DMA_RX_RUNNING = 1,
	DMA_RX_SHUTDOWN = 2,
};
#endif

typedef void (*UART_WAKEUP_CB)(void *);

struct mtk8250_dump {
	unsigned long long start_time;
	unsigned long long end_time;
	unsigned long long trans_time;
	u32 trans_len;
	int r_rx_pos;
	int r_copied;
	unsigned long long tty_port_addr;
	u32 cur_cpu;
	pid_t cur_pid;
	char cur_comm[16]; /* task command name from sched.h */
	unsigned char rec_buf[UART_DUMP_BUF_LEN];
};

struct mtk8250_info_dump {
	unsigned long long rec_total;
	struct mtk8250_dump rec[UART_DUMP_RECORE_NUM];
};

struct mtk8250_inb_dump {
	unsigned long long timestamp;
	u32 notify_size;
};

struct mtk8250_inb_info_dump {
	unsigned long long inb_rec_total;
	unsigned long long inb_rst_total;
	unsigned long long inb_rst_t[UART_DUMP_RECORE_NUM];
	struct mtk8250_inb_dump inb_rec[UART_DUMP_RECORE_NUM];
};

struct mtk8250_uart_info {
	u32 rx_remain[4];
	u32 db5[4];
};

struct mtk8250_reg_data {
	u32 addr;
	u32 mask;
	u32 val;
	u32 toggle;
	u32 addr_sta;
};

struct mtk8250_data {
	int line;
	u32 rx_pos;
	struct clk *uart_clk;
	struct clk *bus_clk;
	u32  baud_rate;
	struct uart_8250_dma *dma;
#ifdef CONFIG_SERIAL_8250_DMA
	enum dma_rx_status rx_status;
#endif
	int rx_wakeup_irq;
	u32 support_hub;
	u32 hub_baud;
	struct mutex uart_mutex;
	u32 support_wakeup;
	u32 support_rtff;
	struct workqueue_struct *uart_workqueue;
	int wakeup_irq;
	atomic_t uart_state;
	atomic_t errflag_state;
	struct mutex clk_mutex;
	atomic_t wakeup_state;
	struct mtk8250_reg_data peri_wakeup_info;
	void __iomem *peri_wakeup_ctl;
	void __iomem *peri_wakeup_sta;
	unsigned long long total_rx_size;
	unsigned long long last_notified_size;
	UART_WAKEUP_CB mtk8250_wakeup_cb;
	void *wakeup_param;
	u32 apdma_peri_cg;
	void __iomem *apdma_peri_cg_addr;
	unsigned long trx_dbg_value;
	u32 log_parse_en;
	u32 tmo_cnt;
	u32 tmo;
	u32 uart_dbg_info[UART_DEBUG_MAX];
	u32 uart_reg_arr[LOG_BUF_SIZE];
	struct err_extra_sta extra_sta;
	atomic_t register_sta;
};

struct mtk8250_comp {
	u32 support_hub;
};

struct mtk8250_reset_data {
	u32 addr;
	u32 addr_set;
	u32 mask_set;
	u32 val_set;
	u32 addr_clr;
	u32 mask_clr;
	u32 val_clr;
};
/* flow control mode */
enum {
	MTK_UART_FC_NONE,
	MTK_UART_FC_SW,
	MTK_UART_FC_HW,
};
/* uart state mode */
enum {
	MTK_UART_DEFAULT,
	MTK_UART_SUSPENDING,
	MTK_UART_RESUMED,
};

enum {
	MTK_UART_REGISTER_NON_ERR,
	MTK_UART_NOT_REGISTERED,
	MTK_UART_REGISTER_FAILED,
};

/* Export Symbols */
int mtk8250_wakeup_callback_register(UART_WAKEUP_CB wakeup_cb, void *wakeup_param);
int mtk8250_uart_hub_is_enable_fw_flow_ctrl_with_inband(void);
void mtk8250_data_dump(void);
int mtk8250_uart_hub_inband_enable_ctrl(int enable);
int mtk8250_uart_hub_inband_is_support(void);
int mtk8250_uart_hub_bt_on_count_inc(void);
int mtk8250_uart_hub_is_txrx_idle(int rx);
int mtk8250_uart_hub_inband_irq_register_cb(UARTHUB_INBAND_IRQ_CB inband_irq_callback);
int mtk8250_uart_hub_inband_set_esc_sta(u32 esc_sta);
int mtk8250_uart_hub_inband_inband_trigger_ctrl(void);
int mtk8250_uart_hub_inband_is_tx_complete(void);
int mtk8250_uart_hub_dump_with_tag(const char *tag);
int mtk8250_uart_dump_bus_status_info(struct tty_struct *tty);
int mtk8250_uart_hub_get_bt_sleep_flow_hw_mech_en(void);
int mtk8250_uart_hub_set_bt_sleep_flow_hw_mech_en(int enable);
int mtk8250_uart_hub_get_host_awake_sta(int dev_index);
int mtk8250_uart_hub_set_host_awake_sta(int dev_index);
int mtk8250_uart_hub_clear_host_awake_sta(int dev_index);
int mtk8250_uart_hub_get_host_bt_awake_sta(int dev_index);
int mtk8250_uart_hub_get_cmm_bt_awake_sta(void);
int mtk8250_uart_hub_get_bt_awake_sta(void);
int mtk8250_uart_dump(struct tty_struct *tty);
void mtk8250_uart_start_record(struct tty_struct *tty);
void mtk8250_uart_start_record_dbg(struct tty_struct *tty, int record);
void mtk8250_uart_reg_debug_dump(struct tty_struct *tty, const char *debug_string);
void mtk8250_uart_end_record(struct tty_struct *tty);
int mtk8250_uart_hub_get_host_fw_own_status(void);
int mtk8250_uart_hub_reset_flow_ctrl(void);
int mtk8250_uart_hub_get_host_wakeup_status(void);
int mtk8250_uart_hub_dev0_set_tx_request(struct tty_struct *tty);
int mtk8250_uart_hub_dev0_set_rx_request(void);
int mtk8250_uart_hub_dev0_clear_tx_request(void);
void mtk8250_set_runtime_active_status(struct tty_struct *tty);
void mtk8250_set_flush_flag(struct tty_struct *tty, bool status);
int mtk8250_uart_hub_dev0_clear_rx_request(struct tty_struct *tty);
int mtk8250_uart_hub_get_uart_cmm_rx_count(void);
int mtk8250_uart_hub_fifo_ctrl(int ctrl);
int mtk8250_uart_hub_assert_bit_ctrl(int ctrl);
int mtk8250_uart_hub_dump(void);
int mtk8250_uart_hub_reset(void);
int mtk8250_uart_hub_register_cb(UARTHUB_IRQ_CB irq_callback);
int mtk8250_uart_hub_enable_bypass_mode(int bypass);
int mtk8250_uart_hub_set_request(struct tty_struct *tty);
int mtk8250_uart_hub_clear_request(void);
int mtk8250_uart_hub_is_assert(void);
int mtk8250_uart_hub_is_ready(void);

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
void uarthub_drv_callbacks_register(struct uarthub_drv_cbs *cb);
void uarthub_drv_callbacks_unregister(void);
#endif

#endif
