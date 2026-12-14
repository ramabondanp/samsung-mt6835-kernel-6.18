// SPDX-License-Identifier: GPL-2.0+
/*
 * Mediatek 8250 driver.
 *
 * Copyright (c) 2014 MundoReader S.L.
 * Author: Matthias Brugger <matthias.bgg@gmail.com>
 */
#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/io.h>
#include <linux/module.h>
#include <linux/of_irq.h>
#include <linux/of_platform.h>
#include <linux/pinctrl/consumer.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/serial_8250.h>
#include <linux/serial_reg.h>
#include <linux/console.h>
#include <linux/dma-mapping.h>
#include <linux/tty.h>
#include <linux/tty_flip.h>
#include <linux/sched/clock.h>
#include <linux/atomic.h>
#include <linux/sched.h>
#include <linux/sched/clock.h>
#include <linux/serial_core.h>
#include <linux/limits.h>

#include "8250.h"
#include "8250_mtk.h"
#include "../serial_base.h"
#include "8250_mtk_debug.h"
#ifdef CONFIG_SERIAL_8250_DMA
#include "mtk-uart-apdma.h"
#include "mtk-uart-apdma-debug.h"
#endif

static struct uarthub_drv_cbs uarthub_drv_cbs;

u32 uart_reg_buf[LOG_BUF_SIZE];
u32 uart_reg_debug_buf[LOG_BUF_SIZE];
u32 uart_reg_debug2_buf[LOG_BUF_SIZE];
struct mtk8250_info_dump rx_record;

static struct mtk8250_reset_data peri_reset = {0};
static struct mtk8250_reg_data peri_wakeup = {0};

static struct mtk8250_data *hub_uart_data;
static u64 wakeup_irq_time;
#if IS_ENABLED(CONFIG_MTK_IRQ_DBG)
extern void mt_irq_dump_status(u32 irq);
#endif

int mtk8250_wakeup_callback_register(UART_WAKEUP_CB wakeup_cb, void *wakeup_param)
{
	if(!hub_uart_data) {
		pr_info("[%s]: data is null!\n", __func__);
		return -ENODEV;
	}

	hub_uart_data->mtk8250_wakeup_cb = wakeup_cb;
	hub_uart_data->wakeup_param = wakeup_param;

	return 0;
}
EXPORT_SYMBOL(mtk8250_wakeup_callback_register);

#if IS_ENABLED(CONFIG_MTK_UARTHUB)
void uarthub_drv_callbacks_register(struct uarthub_drv_cbs *cbs)
{
	uarthub_drv_cbs.open = cbs->open;
	uarthub_drv_cbs.close = cbs->close;
	uarthub_drv_cbs.dev0_is_uarthub_ready = cbs->dev0_is_uarthub_ready;
	uarthub_drv_cbs.get_host_wakeup_status = cbs->get_host_wakeup_status;
	uarthub_drv_cbs.get_host_set_fw_own_status = cbs->get_host_set_fw_own_status;
	uarthub_drv_cbs.dev0_is_txrx_idle = cbs->dev0_is_txrx_idle;
	uarthub_drv_cbs.dev0_set_tx_request = cbs->dev0_set_tx_request;
	uarthub_drv_cbs.dev0_set_rx_request = cbs->dev0_set_rx_request;
	uarthub_drv_cbs.dev0_set_txrx_request = cbs->dev0_set_txrx_request;
	uarthub_drv_cbs.dev0_clear_tx_request = cbs->dev0_clear_tx_request;
	uarthub_drv_cbs.dev0_clear_rx_request = cbs->dev0_clear_rx_request;
	uarthub_drv_cbs.dev0_clear_txrx_request = cbs->dev0_clear_txrx_request;
	uarthub_drv_cbs.get_uart_cmm_rx_count = cbs->get_uart_cmm_rx_count;
	uarthub_drv_cbs.is_assert_state = cbs-> is_assert_state;
	uarthub_drv_cbs.irq_register_cb = cbs->irq_register_cb;
	uarthub_drv_cbs.bypass_mode_ctrl = cbs->bypass_mode_ctrl;
	uarthub_drv_cbs.is_bypass_mode = cbs->is_bypass_mode;
	uarthub_drv_cbs.config_internal_baud_rate = cbs->config_internal_baud_rate;
	uarthub_drv_cbs.config_external_baud_rate = cbs->config_external_baud_rate;
	uarthub_drv_cbs.assert_state_ctrl = cbs->assert_state_ctrl;
	uarthub_drv_cbs.reset_flow_control = cbs->reset_flow_control;
	uarthub_drv_cbs.sw_reset = cbs->sw_reset;
	uarthub_drv_cbs.md_adsp_fifo_ctrl = cbs->md_adsp_fifo_ctrl;
	uarthub_drv_cbs.dump_debug_info = cbs->dump_debug_info;
	uarthub_drv_cbs.dump_debug_info_with_tag = cbs->dump_debug_info_with_tag;
	uarthub_drv_cbs.debug_dump_tx_rx_count = cbs->debug_dump_tx_rx_count;
	uarthub_drv_cbs.inband_irq_register_cb = cbs->inband_irq_register_cb;
	uarthub_drv_cbs.debug_bus_status_info = cbs->debug_bus_status_info;
	uarthub_drv_cbs.get_bt_sleep_flow_hw_mech_en = cbs->get_bt_sleep_flow_hw_mech_en;
	uarthub_drv_cbs.set_bt_sleep_flow_hw_mech_en = cbs->set_bt_sleep_flow_hw_mech_en;
	uarthub_drv_cbs.get_host_awake_sta = cbs->get_host_awake_sta;
	uarthub_drv_cbs.set_host_awake_sta = cbs->set_host_awake_sta;
	uarthub_drv_cbs.clear_host_awake_sta = cbs->clear_host_awake_sta;
	uarthub_drv_cbs.get_host_bt_awake_sta = cbs->get_host_bt_awake_sta;
	uarthub_drv_cbs.get_cmm_bt_awake_sta = cbs->get_cmm_bt_awake_sta;
	uarthub_drv_cbs.get_bt_awake_sta = cbs->get_bt_awake_sta;
	uarthub_drv_cbs.inband_set_esc_sta = cbs->inband_set_esc_sta;
	uarthub_drv_cbs.inband_trigger_ctrl = cbs->inband_trigger_ctrl;
	uarthub_drv_cbs.inband_is_tx_complete = cbs->inband_is_tx_complete;
	uarthub_drv_cbs.inband_enable_ctrl = cbs->inband_enable_ctrl;
	uarthub_drv_cbs.inband_is_support = cbs->inband_is_support;
	uarthub_drv_cbs.bt_on_count_inc = cbs->bt_on_count_inc;
	uarthub_drv_cbs.is_enable_fw_flow_ctrl_with_inband = cbs->is_enable_fw_flow_ctrl_with_inband;
}
EXPORT_SYMBOL(uarthub_drv_callbacks_register);

void uarthub_drv_callbacks_unregister(void)
{
	memset(&uarthub_drv_cbs, 0, sizeof(struct uarthub_drv_cbs));
}
EXPORT_SYMBOL(uarthub_drv_callbacks_unregister);
#endif

static void mtk8250_clear_wakeup(void)
{
	/*clear wakeup*/
	void __iomem *peri_remap_wakeup = NULL;
	void __iomem *peri_remap_wakeup_sta = NULL;

	peri_remap_wakeup = ioremap(peri_wakeup.addr, 0x10);
	if (!peri_remap_wakeup) {
		pr_notice("[%s] peri_remap_wakeup(%x) ioremap fail\n",
			__func__, peri_wakeup.addr);
		return;
	}
	peri_remap_wakeup_sta = ioremap(peri_wakeup.addr_sta, 0x10);
	if (!peri_remap_wakeup_sta) {
		pr_notice("[%s] peri_remap_wakeup_sta(%x) ioremap fail\n",
			__func__, peri_wakeup.addr_sta);
		return;
	}

	UART_REG_WRITE(peri_remap_wakeup,
		((UART_REG_READ(peri_remap_wakeup)
			& (~peri_wakeup.mask)) | peri_wakeup.val));
	UART_REG_WRITE(peri_remap_wakeup,
		((UART_REG_READ(peri_remap_wakeup)
			& (~peri_wakeup.mask)) | peri_wakeup.toggle));
	pr_info("%s wakeup:0x%x sta:0x%x\n", __func__,
		(UART_REG_READ(peri_remap_wakeup)),
		(UART_REG_READ(peri_remap_wakeup_sta)));

	if (peri_remap_wakeup)
		iounmap(peri_remap_wakeup);

	if (peri_remap_wakeup_sta)
		iounmap(peri_remap_wakeup_sta);
}

static void mtk8250_set_wakeup_irq(struct mtk8250_data *data, bool enable)
{
	if (!data) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		return;
	}

	if (enable) {
		/*clear wakeup irq*/
		UART_REG_WRITE(data->peri_wakeup_ctl,
			((readl(data->peri_wakeup_ctl)
			& (~data->peri_wakeup_info.mask)) | data->peri_wakeup_info.val));
		UART_REG_WRITE(data->peri_wakeup_ctl,
			(readl(data->peri_wakeup_ctl) & (~data->peri_wakeup_info.mask)));
		/*enable wakeup irq*/
		UART_REG_WRITE(data->peri_wakeup_ctl,
			(UART_REG_READ(data->peri_wakeup_ctl) | data->peri_wakeup_info.toggle));
	} else {
		/*disable wakeup irq*/
		UART_REG_WRITE(data->peri_wakeup_ctl,
			(UART_REG_READ(data->peri_wakeup_ctl) & (~data->peri_wakeup_info.toggle)));
		/*clear wakeup irq*/
		UART_REG_WRITE(data->peri_wakeup_ctl,
			((readl(data->peri_wakeup_ctl)
			& (~data->peri_wakeup_info.mask)) | data->peri_wakeup_info.val));
		UART_REG_WRITE(data->peri_wakeup_ctl,
			(readl(data->peri_wakeup_ctl) & (~data->peri_wakeup_info.mask)));
	}
}

static void mtk8250_reset_peri(struct uart_8250_port *up)
{
	void __iomem *peri_remap_reset = NULL;
	void __iomem *peri_remap_reset_set = NULL;
	void __iomem *peri_remap_reset_clr = NULL;
	u32 debug_reg = 0;
	u32 peri_reset_begin = 0;
	unsigned long flags;

	peri_remap_reset = ioremap(peri_reset.addr, 0x10);
	if (!peri_remap_reset) {
		pr_notice("[%s] peri_reset(%x) ioremap fail\n",
				__func__, peri_reset.addr);
		return;
	}
	peri_remap_reset_set = ioremap(peri_reset.addr_set, 0x10);
	if (!peri_remap_reset_set) {
		pr_notice("[%s] peri_reset.addr_set(%x) ioremap fail\n",
				__func__, peri_reset.addr_set);
		return;
	}
	peri_remap_reset_clr = ioremap(peri_reset.addr_clr, 0x10);
	if (!peri_remap_reset_clr) {
		pr_notice("[%s] peri_reset.addr_clr(%x) ioremap fail\n",
				__func__, peri_reset.addr_clr);
		return;
	}

	spin_lock_irqsave(&up->port.lock, flags);
	/*clear fifo to avoid only xoff without xon to hub*/
	serial_out(up, UART_FCR, UART_FCR_ENABLE_FIFO | UART_FCR_CLEAR_RCVR |
		UART_FCR_CLEAR_XMIT);
	udelay(2);
	debug_reg = serial_in(up, MTK_UART_DEBUG1);

	UART_REG_WRITE(peri_remap_reset_set,
		((UART_REG_READ(peri_remap_reset)
			& (~peri_reset.mask_set)) | peri_reset.val_set));
	peri_reset_begin = UART_REG_READ(peri_remap_reset);

	UART_REG_WRITE(peri_remap_reset_clr,
		((UART_REG_READ(peri_remap_reset)
			& (~peri_reset.mask_clr)) | peri_reset.val_clr));
	spin_unlock_irqrestore(&up->port.lock, flags);

	pr_info("%s  peri_reset begin:0x%x, peri_reset end:0x%x, 0x64 = [0x%x]\n", __func__,
		peri_reset_begin, (UART_REG_READ(peri_remap_reset)), debug_reg);
	if (peri_remap_reset)
		iounmap(peri_remap_reset);

	if (peri_remap_reset_set)
		iounmap(peri_remap_reset_set);

	if (peri_remap_reset_clr)
		iounmap(peri_remap_reset_clr);
}

static struct uart_8250_port *mtk8250_get_up_from_tty(struct tty_struct *tty)
{
	struct uart_state *state = NULL;
	struct uart_port *port = NULL;
	struct uart_8250_port *up = NULL;

	if (!tty) {
		pr_info("[%s] para error. tty is NULL\n", __func__);
		goto exit;
	}

	state = tty->driver_data;
	if (!state) {
		pr_info("[%s] para error. state is NULL\n", __func__);
		goto exit;
	}

	port = state->uart_port;
	if (!port) {
		pr_info("[%s] para error. port is NULL\n", __func__);
		goto exit;
	}

	up = up_to_u8250p(port);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		goto exit;
	}

exit:
	return up;
}

/*
 * uart disable dma --> avoid new apdma request occurred
 * checking apdma transaction status
 * polling to finish if necessary --> make sure existed apdma request be done
 * uart disable fifo --> clear FIFO
 * uart enable dma --> enable DMA
 * uart enable fifo --> enable fifo after DMA mode enabled
 */
static int mtk8250_clear_fifo(struct tty_struct *tty)
{
	int ret = 0;
	struct uart_8250_port *up = NULL;
	u32 uart_fcr = 0;
	u32 uart_efr = 0;

	up = mtk8250_get_up_from_tty(tty);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		ret = -EINVAL;
		goto exit;
	}

    //disable DMA mode
	serial_out(up, MTK_UART_DMA_EN,
	serial_in(up, MTK_UART_DMA_EN) & (~MTK_UART_DMA_TRX_EN));

	//polling existed apdma request util finish
	#if defined(KERNEL_mtk_uart_apdma_polling_rx_finish)
	if (up->dma && up->dma->rxchan)
		KERNEL_mtk_uart_apdma_polling_rx_finish();
	else
		pr_info("[%s] para error. up->dma,rxchan is NULL\n", __func__);
	#endif

	//disable UART FIFO
	uart_fcr = serial_in(up, MTK_UART_FCR_RD);
	serial_out(up, MTK_UART_FEATURE_SEL, 1);
	uart_efr = serial_in(up, MTK_UART_EFR);
	serial_out(up, MTK_UART_EFR, uart_efr | UART_EFR_ECB);
	serial_out(up, UART_FCR, uart_fcr & (~UART_FCR_ENABLE_FIFO));

	//enable DMA mode
	serial_out(up, MTK_UART_DMA_EN,
		serial_in(up, MTK_UART_DMA_EN) | MTK_UART_DMA_TRX_EN);

	//enable UART FIFO
	serial_out(up, UART_FCR, uart_fcr);
	serial_out(up, MTK_UART_EFR, uart_efr);
	serial_out(up, MTK_UART_FEATURE_SEL, 0);

exit:
	return ret;

}

static int mtk8250_polling_tx_fifo_empty(struct tty_struct *tty)
{
	u32 tx_status = 0, tx_cnt = 0, count = FIFO_POLLING_COUNT;
	u32 xoff_status = 0;
	int ret = 0;
	struct uart_8250_port *up = NULL;

	up = mtk8250_get_up_from_tty(tty);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		ret = -EINVAL;
		goto exit;
	}

	while (count) {
		tx_status = serial_in(up, MTK_UART_DEBUG1) & FIFO_TX_STATUS_MASK; /*0x64*/
		tx_cnt = serial_in(up, MTK_UART_DEBUG4) & FIFO_TX_CNT_MASK;  /*0x70*/
		xoff_status = serial_in(up, UART_MCR) & XOFF_STATUS_MASK;

		if (tx_status || tx_cnt || xoff_status) {
			udelay(FIFO_POLLING_INTERVAL);
			count--;
		} else
			break;
	}

	if (count == 0)
		pr_info("polling failed, tx_status: 0x%x, tx_cnt: 0x%x, xoff_status: 0x%x\n",
			tx_status, tx_cnt, xoff_status);

exit:
	return ret;
}

static void mtk8250_set_rx_threshold(struct uart_8250_port *up, u32 level, u32 val)
{
	u32 uart_fcr = 0;
	u32 uart_efr = 0;
	u32 fcr_config = 0;

	if (level != UART_FCR_R_TRIG_11 && level != UART_FCR_R_TRIG_00 &&
		level != UART_FCR_R_TRIG_01 && level != UART_FCR_R_TRIG_10) {
		pr_info("[%s] invalid para, level: 0x%x\n", __func__, level);
		return;
	}

	if (level == UART_FCR_R_TRIG_11) {
		if ((val == 0) || (val > MTK_UART_FIFO_SIZE - 1)) {
			pr_info("[%s] invalid para, val: 0x%x\n", __func__, val);
			return;
		}
		serial_out(up, MTK_UART_RXTRI_AD, val);
	}

	uart_fcr = serial_in(up, MTK_UART_FCR_RD);
	fcr_config = uart_fcr & ~ UART_FCR_R_TRIG_MASK;
	serial_out(up, MTK_UART_FEATURE_SEL, 1);
	uart_efr = serial_in(up, MTK_UART_EFR);
	serial_out(up, MTK_UART_EFR, uart_efr | UART_EFR_ECB);
	serial_out(up, UART_FCR, fcr_config | level | UART_FCR_ENABLE_FIFO);
	serial_out(up, MTK_UART_EFR, uart_efr);
	serial_out(up, MTK_UART_FEATURE_SEL, 0);
}


#ifdef CONFIG_SERIAL_8250_DMA
static void mtk8250_save_uart_apdma_reg(struct dma_chan *chan, u32 *reg_buf)
{
	#if defined(KERNEL_mtk_save_uart_apdma_reg)
		KERNEL_mtk_save_uart_apdma_reg(chan, reg_buf);
	#endif
}

static void mtk8250_uart_apdma_data_dump(struct dma_chan *chan)
{
	#if defined(KERNEL_mtk_uart_apdma_data_dump)
		KERNEL_mtk_uart_apdma_data_dump(chan);
	#endif
}

static void mtk8250_uart_rx_setting(struct dma_chan *chan, int copied, int total)
{
	#if defined(KERNEL_mtk_uart_rx_setting)
		KERNEL_mtk_uart_rx_setting(chan, copied, total);
	#endif
}

static void mtk8250_uart_apdma_start_record(struct dma_chan *chan)
{
	#if defined(KERNEL_mtk_uart_apdma_start_record)
		KERNEL_mtk_uart_apdma_start_record(chan);
	#endif
}

static void mtk8250_uart_apdma_end_record(struct dma_chan *chan)
{
	#if defined(KERNEL_mtk_uart_apdma_end_record)
		KERNEL_mtk_uart_apdma_end_record(chan);
	#endif
}

static void mtk8250_uart_apdma_debug_dump(const char *debug_string)
{
	#if defined(KERNEL_mtk_uart_apdma_debug_dump)
		KERNEL_mtk_uart_apdma_debug_dump(debug_string);
	#endif
}

static void mtk8250_uart_apdma_record_dbg(int record)
{
	#if defined(KERNEL_mtk_uart_apdma_record_dbg)
		KERNEL_mtk_uart_apdma_record_dbg(record);
	#endif
}

static int mtk8250_uart_rx_dma(struct uart_8250_port *up)
{
	u32 iir = 0;
	u32 tmo = MAX_POLLING_CNT;

	while (tmo--) {
		iir = serial_in(up, UART_IIR);
		if (iir & UART_IIR_NO_INT)
			break;
	}
	serial_out(up, UART_IER, 0);
	return 0;
}

static void mtk8250_uart_get_apdma_rpt(struct dma_chan *chan, u32 *rpt)
{
	#if defined(KERNEL_mtk_uart_get_apdma_rpt)
		KERNEL_mtk_uart_get_apdma_rpt(chan, rpt);
	#endif
}
#endif

static void mtk8250_set_trx_fail_info(struct mtk8250_data *data, unsigned long err)
{
	if (!data)
		return;

	if (err && err <= DEBUG_INFO_MAX)
		set_bit(err, &data->trx_dbg_value);
	else
		data->trx_dbg_value = TRX_DEFAULT_VALUE;
}

static void mtk_save_uart_reg(struct uart_8250_port *up, u32 *reg_buf)
{
	unsigned long flags;

	spin_lock_irqsave(&up->port.lock, flags);
	reg_buf[0] = serial_in(up, UART_LCR);
	serial_out(up, MTK_UART_FEATURE_SEL, 0x01);
	reg_buf[1] = serial_in(up, MTK_UART_HIGHS);
	reg_buf[2] = serial_in(up, MTK_UART_SAMPLE_COUNT);
	reg_buf[3] = serial_in(up, MTK_UART_SAMPLE_POINT);
	reg_buf[4] = serial_in(up, MTK_UART_DLL);
	reg_buf[5] = serial_in(up, MTK_UART_DLH);
	reg_buf[6] = serial_in(up, MTK_UART_FRACDIV_L);
	reg_buf[7] = serial_in(up, MTK_UART_FRACDIV_M);
	reg_buf[8] = serial_in(up, MTK_UART_EFR);
	reg_buf[9] = serial_in(up, MTK_UART_XON1);
	reg_buf[10] = serial_in(up, MTK_UART_XOFF1);
	reg_buf[11] = serial_in(up, MTK_UART_DEBUG0);
	reg_buf[12] = serial_in(up, MTK_UART_DEBUG1);
	reg_buf[13] = serial_in(up, MTK_UART_DEBUG2);
	reg_buf[14] = serial_in(up, MTK_UART_DEBUG3);
	reg_buf[15] = serial_in(up, MTK_UART_DEBUG4);
	reg_buf[16] = serial_in(up, MTK_UART_DEBUG5);
	reg_buf[17] = serial_in(up, MTK_UART_DEBUG6);
	reg_buf[18] = serial_in(up, MTK_UART_DEBUG7);
	reg_buf[19] = serial_in(up, MTK_UART_DEBUG8);
	reg_buf[20] = serial_in(up, UART_IER);
	reg_buf[21] = serial_in(up, UART_IIR);
	reg_buf[22] = serial_in(up, UART_LSR);
	reg_buf[23] = serial_in(up, MTK_UART_DMA_EN);
	reg_buf[24] = serial_in(up, MTK_UART_ESCAPE_DAT);
	reg_buf[25] = serial_in(up, MTK_UART_ESCAPE_EN);
	reg_buf[26] = serial_in(up, MTK_UART_XON2);
	reg_buf[27] = serial_in(up, MTK_UART_XOFF2);
	reg_buf[28] = serial_in(up, MTK_UART_FCR_RD);
	reg_buf[29] = serial_in(up, UART_MCR);
	reg_buf[30] = serial_in(up, MTK_UART_RXTRI_AD);
	reg_buf[31] = serial_in(up, MTK_UART_INB_WORD);
	reg_buf[32] = serial_in(up, MTK_UART_USB_MODE);
	serial_out(up, MTK_UART_FEATURE_SEL, 0x00);
	spin_unlock_irqrestore(&up->port.lock, flags);
}

static void mtk8250_debug_regs_dump(struct uart_8250_port *up, const char *str)
{
	struct mtk8250_data *data = NULL;
	struct uart_port *port = NULL;

	if (!up) {
		pr_info("%s: up is null\n", __func__);
		return;
	}
	if (!str)
		str = "N/A";
	data = up->port.private_data;
	port = &up->port;
	if (!data || !port) {
		pr_info("[%s] para error. data/port is NULL\n", __func__);
		return;
	}
	mtk_save_uart_reg(up, uart_reg_buf);
	pr_info("[%s][%s] line[%d] lcr[0x%x] hs-count-point-dll-dlh_frl-frm[0x%x 0x%x 0x%x "
		"0x%x 0x%x 0x%x 0x%x] efr[0x%x] xon-xoff[0x%x 0x%x] ier[0x%x] lsr[0x%x] "
		"dma_en[0x%x] INB=[0x%x] db0-db8[0x%x 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x 0x%x] "
		"iir[0x%x] fcr[0x%x] mcr[0x%x] esc_dat[0x%x] esc_en[0x%x] rxtri_ad[0x%x] usb[0x%x] "
		"clk[%d] baud[%d]\n",
		__func__, str, data->line, uart_reg_buf[0], uart_reg_buf[1], uart_reg_buf[2],
		uart_reg_buf[3], uart_reg_buf[4], uart_reg_buf[5], uart_reg_buf[6],
		uart_reg_buf[7], uart_reg_buf[8], uart_reg_buf[9], uart_reg_buf[10],
		uart_reg_buf[20], uart_reg_buf[22], uart_reg_buf[23], uart_reg_buf[31],
		uart_reg_buf[11], uart_reg_buf[12], uart_reg_buf[13], uart_reg_buf[14],
		uart_reg_buf[15], uart_reg_buf[16], uart_reg_buf[17], uart_reg_buf[18],
		uart_reg_buf[19], uart_reg_buf[21], uart_reg_buf[28],uart_reg_buf[29],
		uart_reg_buf[24], uart_reg_buf[25],uart_reg_buf[30], uart_reg_buf[32],
		port->uartclk, data->baud_rate);
}

void mtk8250_data_dump(void)
{
#ifdef CONFIG_UART_DATA_RECORD
	int idx = 0;
	int count = 0;

	if (rx_record.rec_total > UART_DUMP_RECORE_NUM)
		idx = (u32)((rx_record.rec_total) % UART_DUMP_RECORE_NUM);

	while (count < min_t(unsigned long long, UART_DUMP_RECORE_NUM, rx_record.rec_total)) {
		u32 cnt_ = 0;
		u32 cyc_ = 0;
		u32 len_ = rx_record.rec[idx].trans_len;
		unsigned char raw_buf[256 * 3 + 4];
		const unsigned char *ptr = rx_record.rec[idx].rec_buf;
		unsigned long long start_sec = rx_record.rec[idx].start_time;
		unsigned long long end_sec = rx_record.rec[idx].end_time;
		unsigned long start_ns = do_div(start_sec, 1000000000);
		unsigned long end_ns = do_div(end_sec, 1000000000);

		pr_info("[%s] [%s: %5lu.%06lu] [%s: %5lu.%06lu] total=%llu, idx=%d,"
			"len=%d, pos=%d, copy=%d, tty_port=0x%llx, cpu=%d, pid=%d, comm=%s\n",
			__func__, "rx_complete_start", (unsigned long)start_sec, start_ns / 1000,
			"rx_complete_end", (unsigned long)end_sec, end_ns / 1000,
			rx_record.rec_total, idx,
			len_, rx_record.rec[idx].r_rx_pos, rx_record.rec[idx].r_copied,
			rx_record.rec[idx].tty_port_addr, rx_record.rec[idx].cur_cpu,
			rx_record.rec[idx].cur_pid, rx_record.rec[idx].cur_comm);

		if (len_ <= UART_DUMP_BUF_LEN) {
			if (len_ > 256)
				len_ = 256;
			for (cyc_ = 0; cyc_ < len_;) {
				u32 cnt_min = (((len_ - cyc_) < 256) ?
								(len_ - cyc_) : 256);

				for (cnt_ = 0; cnt_ < cnt_min; cnt_++)
					(void)snprintf(raw_buf + 3 * cnt_, 4, "%02X ",
						ptr[cnt_ + cyc_]);
				raw_buf[3 * cnt_] = '\0';
				pr_info("[%s] [dma_rx] Rx[%d] data=%s\n", __func__, cyc_, raw_buf);
				cyc_ += 256;
			}
		}
		count++;
		idx++;
		idx = idx%UART_DUMP_RECORE_NUM;
	}

#else
	pr_info("[%s] UART_DATA_RECORD is not config\n", __func__);
#endif
}

int mtk8250_uart_hub_inband_enable_ctrl(int enable)
{
	if (uarthub_drv_cbs.inband_enable_ctrl)
		return uarthub_drv_cbs.inband_enable_ctrl(enable);
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_inband_enable_ctrl);

int mtk8250_uart_hub_inband_is_support(void)
{
	if (uarthub_drv_cbs.inband_is_support)
		return uarthub_drv_cbs.inband_is_support();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_inband_is_support);

int mtk8250_uart_hub_bt_on_count_inc(void)
{
	if (uarthub_drv_cbs.bt_on_count_inc)
		return uarthub_drv_cbs.bt_on_count_inc();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_bt_on_count_inc);

int mtk8250_uart_hub_is_txrx_idle(int rx)
{
	if (uarthub_drv_cbs.dev0_is_txrx_idle)
		return uarthub_drv_cbs.dev0_is_txrx_idle(rx);
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_is_txrx_idle);

int mtk8250_uart_hub_dump_with_tag(const char *tag)
{
	if (uarthub_drv_cbs.dump_debug_info_with_tag)
		return uarthub_drv_cbs.dump_debug_info_with_tag(tag);
	return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_dump_with_tag);

int mtk8250_uart_dump_bus_status_info(struct tty_struct *tty)
{
	int ret = 0;
	struct uart_state *state = NULL;
	struct uart_port *port = NULL;
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;
	u32 uart_dbg_reg[LOG_BUF_SIZE];
	u32 apdma_rx_reg_buf[LOG_BUF_SIZE];

	if (!tty) {
		pr_info("[%s] para error. tty is NULL\n", __func__);
		ret = -EINVAL;
		goto err_exit;
	}
	state = tty->driver_data;
	if (!state) {
		pr_info("[%s] para error. state is NULL\n", __func__);
		ret = -EINVAL;
		goto err_exit;
	}
	port = state->uart_port;
	if (!port) {
		pr_info("[%s] para error. port is NULL\n", __func__);
		ret = -EINVAL;
		goto err_exit;
	}
	up = up_to_u8250p(port);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		ret = -EINVAL;
		goto err_exit;
	}
	data = port->private_data;
	if (!data) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		ret = -EINVAL;
		goto err_exit;
	}
	mutex_lock(&data->uart_mutex);

	/*save uart reg*/
	mtk_save_uart_reg(up, uart_dbg_reg);
	/*save apdma reg*/
	#ifdef CONFIG_SERIAL_8250_DMA
	if (!up->dma || !up->dma->rxchan ||
		!up->dma->txchan) {
		pr_info("[%s] para error. up->dma,rx,tx is NULL\n", __func__);
		ret = -EINVAL;
		goto err_unlock_exit;
	}
	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(true);
		#endif
	}
	mtk8250_save_uart_apdma_reg(up->dma->rxchan, apdma_rx_reg_buf);
	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(false);
		#endif
	}
	#endif
	/*dump uart reg info*/
	pr_info("[%s] db0=0x%x,db1=0x%x,db2=0x%x,db3=0x%x,db4=0x%x,db5=0x%x,db6=0x%x,"
		"db7=0x%x,db8=0x%x,lsr=0x%x,dma_en=0x%x,fcr=0x%x, efr=0x%x, rxtri_ad=0x%x\n",
		__func__, uart_dbg_reg[11], uart_dbg_reg[12], uart_dbg_reg[13],
		uart_dbg_reg[14], uart_dbg_reg[15], uart_dbg_reg[16], uart_dbg_reg[17],
		uart_dbg_reg[18], uart_dbg_reg[19], uart_dbg_reg[22], uart_dbg_reg[23],
		uart_dbg_reg[28], uart_dbg_reg[8], uart_dbg_reg[30]);

	/*dump apdma reg info*/
	#ifdef CONFIG_SERIAL_8250_DMA
	pr_info("[%s] [apdma_rx] int_flag=0x%x,int_en=0x%x,en=0x%x,flush=0x%x,addr=0x%x,len=0x%x,"
		"thre=0x%x,wpt=0x%x,rpt=0x%x,int_sz=0x%x,valid_sz=0x%x,left_sz=0x%x,debug=0x%x\n",
		__func__, apdma_rx_reg_buf[0], apdma_rx_reg_buf[1], apdma_rx_reg_buf[2],
		apdma_rx_reg_buf[3], apdma_rx_reg_buf[4], apdma_rx_reg_buf[5], apdma_rx_reg_buf[6],
		apdma_rx_reg_buf[7], apdma_rx_reg_buf[8], apdma_rx_reg_buf[9], apdma_rx_reg_buf[10],
		apdma_rx_reg_buf[11], apdma_rx_reg_buf[12]);
	#endif

	/*dump uarthub reg info*/
	if (uarthub_drv_cbs.debug_bus_status_info)
		uarthub_drv_cbs.debug_bus_status_info("8250_uarthub");

err_unlock_exit:
	mutex_unlock(&data->uart_mutex);
err_exit:
	return ret;
}
EXPORT_SYMBOL(mtk8250_uart_dump_bus_status_info);

int mtk8250_uart_hub_get_bt_sleep_flow_hw_mech_en(void)
{
	if (uarthub_drv_cbs.get_bt_sleep_flow_hw_mech_en)
		return uarthub_drv_cbs.get_bt_sleep_flow_hw_mech_en();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_bt_sleep_flow_hw_mech_en);

int mtk8250_uart_hub_set_bt_sleep_flow_hw_mech_en(int enable)
{
	if (uarthub_drv_cbs.set_bt_sleep_flow_hw_mech_en)
		return uarthub_drv_cbs.set_bt_sleep_flow_hw_mech_en(enable);
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_set_bt_sleep_flow_hw_mech_en);

int mtk8250_uart_hub_get_host_awake_sta(int dev_index)
{
	if (uarthub_drv_cbs.get_host_awake_sta)
		return uarthub_drv_cbs.get_host_awake_sta(dev_index);
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_host_awake_sta);

int mtk8250_uart_hub_set_host_awake_sta(int dev_index)
{
	int ret = 0;

	if (uarthub_drv_cbs.set_host_awake_sta) {
		ret = uarthub_drv_cbs.set_host_awake_sta(dev_index);
		return ret;
	}

	return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_set_host_awake_sta);

int mtk8250_uart_hub_clear_host_awake_sta(int dev_index)
{
	if (uarthub_drv_cbs.clear_host_awake_sta)
		return uarthub_drv_cbs.clear_host_awake_sta(dev_index);
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_clear_host_awake_sta);

int mtk8250_uart_hub_get_host_bt_awake_sta(int dev_index)
{
	if (uarthub_drv_cbs.get_host_bt_awake_sta)
		return uarthub_drv_cbs.get_host_bt_awake_sta(dev_index);
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_host_bt_awake_sta);

int mtk8250_uart_hub_get_cmm_bt_awake_sta(void)
{
	if (uarthub_drv_cbs.get_cmm_bt_awake_sta)
		return uarthub_drv_cbs.get_cmm_bt_awake_sta();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_cmm_bt_awake_sta);

int mtk8250_uart_hub_get_bt_awake_sta(void)
{
	if (uarthub_drv_cbs.get_bt_awake_sta)
		return uarthub_drv_cbs.get_bt_awake_sta();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_bt_awake_sta);

int mtk8250_uart_dump(struct tty_struct *tty)
{
	int ret = 0;
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;
	u32 uart_reg_buf[LOG_BUF_SIZE];
	u32 apdma_rx_reg_buf[LOG_BUF_SIZE];
	u32 apdma_tx_reg_buf[LOG_BUF_SIZE];

	up = mtk8250_get_up_from_tty(tty);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		ret = -EINVAL;
		goto err_exit;
	}
	data = up->port.private_data;
	if (!data) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		ret = -EINVAL;
		goto err_exit;
	}
	mutex_lock(&data->uart_mutex);

	if (data->support_hub != 1) {
		pr_info("%s: current port is not hub port\n", __func__);
		ret = -EINVAL;
		goto err_unlock_exit;
	}

	memset(uart_reg_buf, 0, LOG_BUF_SIZE);
	memset(apdma_rx_reg_buf, 0, LOG_BUF_SIZE);
	memset(apdma_tx_reg_buf, 0, LOG_BUF_SIZE);
	mtk_save_uart_reg(up, uart_reg_buf);

#ifdef CONFIG_SERIAL_8250_DMA
	if (!up->dma || !up->dma->rxchan ||
		!up->dma->txchan) {
		pr_info("[%s] para error. up->dma,rx,tx is NULL\n", __func__);
		ret = -EINVAL;
		goto err_unlock_exit;
	}
	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(true);
		#endif
	}
	mtk8250_save_uart_apdma_reg(up->dma->rxchan, apdma_rx_reg_buf);
	mtk8250_save_uart_apdma_reg(up->dma->txchan, apdma_tx_reg_buf);
	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(false);
		#endif
	}
#endif

	mtk8250_uart_hub_dump_with_tag("8250_uarthub");

	pr_info("[%s] line=%d,lcr=0x%x,hs=0x%x,count=0x%x,point=0x%x,dll=0x%x,dlh=0x%x,frel=0x%x,"
		"frem=0x%x,efr=0x%x,xon1=0x%x,xoff1=0x%x,ier=0x%x,lsr=0x%x,dma_en=0x%x, INB[0x%x],"
		"db0=0x%x,db1=0x%x,db2=0x%x,db3=0x%x,db4=0x%x,db5=0x%x,db6=0x%x,db7=0x%x,db8=0x%x,"
		"iir=0x%x,fcr=0x%x,mcr=0x%x,esc_dat=0x%x,esc_en=0x%x\n",
		__func__, data->line, uart_reg_buf[0], uart_reg_buf[1], uart_reg_buf[2],
		uart_reg_buf[3], uart_reg_buf[4], uart_reg_buf[5], uart_reg_buf[6],
		uart_reg_buf[7], uart_reg_buf[8], uart_reg_buf[9], uart_reg_buf[10],
		uart_reg_buf[20], uart_reg_buf[22], uart_reg_buf[23], uart_reg_buf[31],
		uart_reg_buf[11], uart_reg_buf[12], uart_reg_buf[13],uart_reg_buf[14],
		uart_reg_buf[15], uart_reg_buf[16], uart_reg_buf[17],uart_reg_buf[18],
		uart_reg_buf[19],uart_reg_buf[21], uart_reg_buf[28],uart_reg_buf[29],
		uart_reg_buf[24], uart_reg_buf[25]);

#ifdef CONFIG_SERIAL_8250_DMA
	pr_info("[%s] [apdma_rx] int_flag=0x%x,int_en=0x%x,en=0x%x,flush=0x%x,addr=0x%x,len=0x%x,"
		"thre=0x%x,wpt=0x%x,rpt=0x%x,int_sz=0x%x,valid_sz=0x%x,left_sz=0x%x,debug=0x%x,"
		"[apdma_tx] int_flag=0x%x,int_en=0x%x,en=0x%x,flush=0x%x,addr=0x%x,len=0x%x,"
		"thre=0x%x,wpt=0x%x,rpt=0x%x,int_sz=0x%x,valid_sz=0x%x,left_sz=0x%x,debug=0x%x\n",
		__func__, apdma_rx_reg_buf[0], apdma_rx_reg_buf[1], apdma_rx_reg_buf[2],
		apdma_rx_reg_buf[3], apdma_rx_reg_buf[4], apdma_rx_reg_buf[5], apdma_rx_reg_buf[6],
		apdma_rx_reg_buf[7], apdma_rx_reg_buf[8], apdma_rx_reg_buf[9], apdma_rx_reg_buf[10],
		apdma_rx_reg_buf[11], apdma_rx_reg_buf[12],
		apdma_tx_reg_buf[0], apdma_tx_reg_buf[1], apdma_tx_reg_buf[2],apdma_tx_reg_buf[3],
		apdma_tx_reg_buf[4], apdma_tx_reg_buf[5], apdma_tx_reg_buf[6],apdma_tx_reg_buf[7],
		apdma_tx_reg_buf[8], apdma_tx_reg_buf[9], apdma_tx_reg_buf[10],apdma_tx_reg_buf[11],
		apdma_tx_reg_buf[12]);
	mtk8250_uart_apdma_data_dump(up->dma->rxchan);
	mtk8250_uart_apdma_data_dump(up->dma->txchan);
#endif

#if !IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
#if IS_ENABLED(CONFIG_MTK_IRQ_DBG)
	if (data->wakeup_irq)
		mt_irq_dump_status(data->wakeup_irq);
#endif
#endif

err_unlock_exit:
	mutex_unlock(&data->uart_mutex);

err_exit:
	mtk8250_data_dump();
	return ret;
}
EXPORT_SYMBOL(mtk8250_uart_dump);

/*
 * In order to prevent use after free,
 * uart_mutex should be used for protection
 * when calling this API.
 */
static void mtk8250_uart_init_dbg_sta(struct uart_8250_port *up)
{
	struct mtk8250_data *data = NULL;
	u32 log_parse_en, tmo_cnt;
	unsigned long long tmo;

	if (!up || !up->dma || !up->dma->txchan || !up->dma->rxchan)
		return;

	data = up->port.private_data;
	if (!data)
		return;

	log_parse_en = data->log_parse_en;
	tmo_cnt = data->tmo_cnt;
	tmo = data->tmo;

	memset(data->uart_dbg_info, 0, sizeof(data->uart_dbg_info));
	memset(&data->extra_sta, 0, sizeof(data->extra_sta));
	/* xoff_dect default is 1(xoff has been received),
	 * during the timeout period, it is detected by the
	 * AND operation whether it is in xon status.
	 */
	data->extra_sta.xoff_dect = 1;
	mtk8250_set_trx_fail_info(data, TRX_DEFAULT_VALUE);
	#if defined(KERNEL_mtk_uart_apdma_init_dbg_sta)
	mtk_uart_apdma_init_dbg_sta(up->dma->txchan, log_parse_en, tmo_cnt, tmo);
	mtk_uart_apdma_init_dbg_sta(up->dma->rxchan, log_parse_en, tmo_cnt, tmo);
	#endif
}

void mtk8250_uart_start_record(struct tty_struct *tty)
{
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;

	up = mtk8250_get_up_from_tty(tty);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		return;
	}
	data = up->port.private_data;
	if (!data) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		return;
	}

	mtk_save_uart_reg(up, data->uart_reg_arr);

	if (data->support_hub && uarthub_drv_cbs.debug_dump_tx_rx_count)
		uarthub_drv_cbs.debug_dump_tx_rx_count("mtk8250_uarthub", DUMP0);

#ifdef CONFIG_SERIAL_8250_DMA
	mutex_lock(&data->uart_mutex);
	if (!up->dma || !up->dma->rxchan ||
		!up->dma->txchan) {
		pr_info("[%s] para error. up->dma,rx,tx is NULL\n", __func__);
		mutex_unlock(&data->uart_mutex);
		return;
	}
	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(true);
		#endif
	}
	mtk8250_uart_init_dbg_sta(up);
	mtk8250_uart_apdma_start_record(up->dma->rxchan);
	mtk8250_uart_apdma_start_record(up->dma->txchan);
	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(false);
		#endif
	}
	mutex_unlock(&data->uart_mutex);
#endif
}
EXPORT_SYMBOL(mtk8250_uart_start_record);

void mtk8250_uart_start_record_dbg(struct tty_struct *tty, int record)
{
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;

	up = mtk8250_get_up_from_tty(tty);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		return;
	}
	data = up->port.private_data;
	if (!data) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		return;
	}

#ifdef CONFIG_SERIAL_8250_DMA
	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(true);
		#endif
	}
	mtk8250_uart_apdma_record_dbg(record);
	if (record == 0)
		mtk_save_uart_reg(up, uart_reg_debug_buf);
	else
		mtk_save_uart_reg(up, uart_reg_debug2_buf);

	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(false);
		#endif
	}
#endif
}
EXPORT_SYMBOL(mtk8250_uart_start_record_dbg);

void mtk8250_uart_reg_debug_dump(struct tty_struct *tty, const char *debug_string)
{
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;

	up = mtk8250_get_up_from_tty(tty);

	if (!up) {
		pr_info("[%s] parameter error: 'up' is NULL - %s\n", __func__, debug_string);
		return;
	}
	data = up->port.private_data;
	if (!data) {
		pr_info("[%s] parameter error: 'data' is NULL - %s\n", __func__, debug_string);
		return;
	}

#ifdef CONFIG_SERIAL_8250_DMA
	if (data->support_wakeup) {
	#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(true);
	#endif
	}
	mtk8250_uart_apdma_debug_dump(debug_string);
	if (data->support_wakeup) {
	#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(false);
	#endif
	}
#endif

	pr_info("[%s] %s - UART start State: db0=0x%x, db1=0x%x, db2=0x%x, db3=0x%x, db4=0x%x,"
		" db5=0x%x, db6=0x%x, db7=0x%x, db8=0x%x, lsr=0x%x, dma_en=0x%x, iir=0x%x,"
		" ier=0x%x, fcr=0x%x, INB=0x%x RXTRIG=0x%x | UART end state: db0=0x%x, db1=0x%x, db2=0x%x,"
		" db3=0x%x, db4=0x%x, db5=0x%x, db6=0x%x, db7=0x%x, db8=0x%x, lsr=0x%x,"
		" dma_en=0x%x, iir=0x%x, ier=0x%x, fcr=0x%x, INB=0x%x, RXTRIG=0x%x,"
		" before-apdma_clk db5=0x%x, db6=0x%x, db7=0x%x, db8 =0x%x\n",
		__func__, debug_string,
		uart_reg_debug_buf[11], uart_reg_debug_buf[12], uart_reg_debug_buf[13],
		uart_reg_debug_buf[14], uart_reg_debug_buf[15], uart_reg_debug_buf[16],
		uart_reg_debug_buf[17], uart_reg_debug_buf[18], uart_reg_debug_buf[19],
		uart_reg_debug_buf[22], uart_reg_debug_buf[23],uart_reg_debug_buf[21],
		uart_reg_debug_buf[20], uart_reg_debug_buf[28], uart_reg_debug_buf[31],
		uart_reg_debug_buf[30],

		uart_reg_debug2_buf[11], uart_reg_debug2_buf[12], uart_reg_debug2_buf[13],
		uart_reg_debug2_buf[14], uart_reg_debug2_buf[15], uart_reg_debug2_buf[16],
		uart_reg_debug2_buf[17],uart_reg_debug2_buf[18], uart_reg_debug2_buf[19],
		uart_reg_debug2_buf[22], uart_reg_debug2_buf[23],uart_reg_debug2_buf[21],
		uart_reg_debug2_buf[20], uart_reg_debug2_buf[28], uart_reg_debug2_buf[31],
		uart_reg_debug2_buf[30],uart_reg_debug2_buf[32],uart_reg_debug2_buf[33],
		uart_reg_debug2_buf[34],uart_reg_debug2_buf[35]);
}
EXPORT_SYMBOL(mtk8250_uart_reg_debug_dump);


static void mtk8250_handle_apdma_err(unsigned long err_sta, int dir, struct err_extra_sta *extra,
						u32 tmo_cnt)
{
	u32 i;
	unsigned long bit;

	for (i = 0; i < ARRAY_SIZE(uart_dma_err_table); ++i) {
		bit = uart_dma_err_table[i].err_sta;

		/* DMA_RXERR_WQ/DMA_TXERR_IRQ_PENDING need to be parsed with extra status.
		 * DMA_RXERR_NOE: already processed.
		 */
		if ((dir == DMA_DEV_TO_MEM && bit == DMA_RXERR_WQ) ||
			(dir == DMA_DEV_TO_MEM && bit == DMA_RXERR_NOE) ||
			(dir == DMA_MEM_TO_DEV && bit == DMA_TXERR_THD_PENDING)) {
			continue;
		}
		/* whether the current err_bit is set to 1. */
		if (test_bit(bit, &err_sta)) {
			/* whether the current bit belongs to the TRX EXIT set. */
			if (BIT(bit) & APDMA_TRX_EXIT)
				UART_DUMP_LOG_INFO(
					uart_dma_err_table[i].is_err,
					uart_dma_err_table[i].event,
					DEBUG_TAG,
					"%s", APDMA_EXIT_NAME(bit));
			else
				UART_DUMP_LOG_INFO(
					uart_dma_err_table[i].is_err,
					uart_dma_err_table[i].event,
					DEBUG_TAG,
					"%s", dir == DMA_MEM_TO_DEV ? "DMATX_ERR" : "DMARX_ERR"
				);
		}
	}
	/* Err types that require additional status for parsing. */
	if (dir == DMA_DEV_TO_MEM && extra) {
		if (extra->work_sta > 3)
			pr_info("[%s] work_sta is out of range[0, 3]\n", __func__);
		else {
			if ((test_bit(DMA_RXERR_WQ, &err_sta) && (extra->work_sta > 1 &&
					extra->work_sta <= 3)) || (extra->wq_user >= tmo_cnt))
				UART_DUMP_LOG_INFO(1, log_tty_wq_blocked_by_user, DEBUG_TAG,
					"work_status: %s, pending times:%d", work_status[extra->work_sta],
					extra->wq_user);
			else if ((test_bit(DMA_RXERR_WQ, &err_sta) &&
					extra->work_sta == 1) || (extra->wq_sys >= tmo_cnt))
				UART_DUMP_LOG_INFO(1, log_tty_wq_blocked_by_sys, DEBUG_TAG,
					"work_status: %s,pending times:%d", work_status[extra->work_sta],
					extra->wq_sys);
		}

	} else if (dir == DMA_MEM_TO_DEV && extra) {
		if (((test_bit(DMA_TXERR_THD_PENDING, &err_sta) && extra->tx_running)
			|| extra->tx_running >= tmo_cnt) && !(err_sta & APDMA_TX_EXIT))
			UART_DUMP_LOG_INFO(1, log_apdma_tx_irq_thread_pending,
					DEBUG_TAG, "pending times:%d", extra->tx_running);
	}
}

static void mtk8250_handle_uart_trx_err(struct mtk8250_data *data)
{
	unsigned long bit;
	u32 i;

	if (!data)
		return;

	for (i = 0; i < ARRAY_SIZE(uart_trx_err_table); ++i) {
		bit = uart_trx_err_table[i].err_sta;
		if (test_bit(bit, &data->trx_dbg_value))
			UART_DUMP_LOG_INFO(
				uart_trx_err_table[i].is_err,
				uart_trx_err_table[i].event,
				DEBUG_TAG, "");
	}
}


static int mtk8250_uart_get_tty_work_sta(struct uart_8250_port *up)
{
	if (!up) {
		pr_info("[%s] up is null\n", __func__);
		return 0;
	}
	if (!up->port.state) {
		pr_info("[%s] up->port.state is null\n", __func__);
		return 0;
	}
	return work_busy(&up->port.state->port.buf.work);
}

static void mtk8250_uart_parse_debug_regs(const u32 *regs, u32 *debug_info)
{
	if (!regs || !debug_info) {
		pr_info("[%s] regs or debug_info is NULL\n", __func__);
		return;
	}

	/* remain_cnt in pclk domain:db4[5:0]; db7[5:0]; */
	debug_info[PCLK_TX_REMAIN] = regs[15] & 0x3F;
	debug_info[PCLK_RX_REMAIN] = regs[18] & 0x3F;

	/* remain_cnt in bclk domain: db5[3:0]<<2 | db4[7:6] */
	debug_info[BCLK_TX_REMAIN] = ((regs[16] & 0x0F) << 2) | ((regs[15] >> 6) & 0x03);

	/* trx fifo in dma mode: db3[7:2]; db6[7:2] */
	debug_info[DMA_TX_TOTAL_CNT] = (regs[14] >> 2) & 0x3F;
	debug_info[DMA_RX_TOTAL_CNT] = (regs[18] >> 2) & 0x3F;

	/* xoff_status: db8[3] */
	debug_info[XOFF_DETECTED] = (regs[19] & 0x8);

}

/*
 * This api is used to parse the debug registers and
 * print out the current problems that may occur by
 * fixing the pattern.
 */
static void mtk8250_uart_record_parse(struct uart_8250_port *up, u32 *end_reg)
{
	u32 tx_cnt, tx_cnt2, rx_cnt, rx_cnt2, tmo_cnt;
	unsigned long dma_tx_err_sta, dma_rx_err_sta;
	unsigned long dma_tx_ctrl, dma_rx_ctrl;
	u32 *dma_txdbg, *dma_rxdbg;
	struct mtk8250_data *data = NULL;

	if (!up || !end_reg) {
		pr_info("[%s] parse param is error\n", __func__);
		return;
	}
	data = up->port.private_data;
	if (!data) {
		pr_info("[%s] data is error\n", __func__);
		return;
	}
	/* Parse uart tx/rx bycnt before and timeout */
	tx_cnt = MTK8250_CAL_UART_BYCNT(data->uart_reg_arr[13], data->uart_reg_arr[14]);
	tx_cnt2 = MTK8250_CAL_UART_BYCNT(end_reg[13], end_reg[14]);
	rx_cnt = MTK8250_CAL_UART_BYCNT(data->uart_reg_arr[16], data->uart_reg_arr[17]);
	rx_cnt2 = MTK8250_CAL_UART_BYCNT(end_reg[16], end_reg[17]);

	tmo_cnt = data->tmo_cnt;

	data->extra_sta.work_sta = mtk8250_uart_get_tty_work_sta(up);
	data->extra_sta.tx_change = (tx_cnt2 - tx_cnt);
	data->extra_sta.rx_change = (rx_cnt2 - rx_cnt);

	/* Get the current dma tx err status, this err_sta is a bitwise OR structure. */
	#if defined(KERNEL_mtk_uart_apdma_get_trx_err_sta)
	dma_tx_err_sta = mtk_uart_apdma_get_trx_err_sta(up->dma->txchan, DMA_MEM_TO_DEV);
	dma_rx_err_sta = mtk_uart_apdma_get_trx_err_sta(up->dma->rxchan, DMA_DEV_TO_MEM);
	#endif

	/* Parse the dma reg that does ont meet the expected val and return its index. */
	#if defined(KERNEL_mtk_uart_apdma_get_ctrl_bits)
	dma_txdbg = mtk_uart_apdma_get_ctrl_bits(up->dma->txchan, &dma_tx_ctrl);
	dma_rxdbg = mtk_uart_apdma_get_ctrl_bits(up->dma->rxchan, &dma_rx_ctrl);
	#endif
	/* Traverse and print reg according to index. */
	if (dma_txdbg)
		FOR_EACH_APDMA_REG_CONTROL_BIT(dma_txdbg, dma_tx_ctrl, DMA_DEBUG_INFO_MAX,
			DMA_MEM_TO_DEV);
	if (dma_rxdbg)
		FOR_EACH_APDMA_REG_CONTROL_BIT(dma_rxdbg, dma_rx_ctrl, DMA_DEBUG_INFO_MAX,
			DMA_DEV_TO_MEM);

	/* Parse the uart debug reg that does ont meet the expected val, and print related error. */
	mtk8250_uart_parse_debug_regs(end_reg, data->uart_dbg_info);
	UART_DUMP_DEBUG_INFO(data->uart_dbg_info, sizeof(data->uart_dbg_info));

	if (data->extra_sta.frame_err)
		UART_DUMP_LOG_INFO(1, log_apuart_frame_err, DEBUG_TAG, "");
	/* continuously detected or the xoff is received more than 3 times in timeout stage */
	if (data->extra_sta.xoff_dect || data->extra_sta.xoff_cnt >= tmo_cnt)
		UART_DUMP_LOG_INFO(1, log_apuart_det_xoff, DEBUG_TAG, "");

	/*
	 * Check if the UART RX is not receiving data:
	 * 1. NO abnormal trx exit event occurred.
	 * 2. APDMA rx has indicated that the rx has not rev data.
	 * 3. UART tx bynct is change, but rx no change.
	 */
	if ((!TX_EXITED(dma_tx_err_sta)) && (!RX_EXITED(dma_rx_err_sta))
		&& test_bit(DMA_RXERR_NOE, &dma_rx_err_sta)
		&& (data->extra_sta.tx_change) && (data->extra_sta.rx_change == 0))
		UART_DUMP_LOG_INFO(1, log_apuart_rx_no_event, DEBUG_TAG,
			"uart tx_change: %d, rx_change: %d",
			data->extra_sta.tx_change, data->extra_sta.rx_change);

	if (dma_tx_err_sta)
		mtk8250_handle_apdma_err(dma_tx_err_sta, DMA_MEM_TO_DEV, &data->extra_sta, tmo_cnt);
	if (dma_rx_err_sta)
		mtk8250_handle_apdma_err(dma_rx_err_sta, DMA_DEV_TO_MEM, &data->extra_sta, tmo_cnt);

	mtk8250_handle_uart_trx_err(data);

}

void mtk8250_uart_end_record(struct tty_struct *tty)
{
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;
	u32 uart_dbg_reg[LOG_BUF_SIZE];
	int work_sta = 0, tx_is_parsed, rx_is_parsed;

	up = mtk8250_get_up_from_tty(tty);
	if (!up) {
		pr_info("[%s] para error. up is NULL\n", __func__);
		return;
	}
	data = up->port.private_data;
	if (!data) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		return;
	}

	mtk_save_uart_reg(up, uart_dbg_reg);

	pr_info("[%s][line:%d] start db0=0x%x,db1=0x%x,db2=0x%x,db3=0x%x,db4=0x%x,db5=0x%x,db6=0x%x,"
		"db7=0x%x,db8=0x%x,lsr=0x%x,dma_en=0x%x,iir=0x%x,ier=0x%x,fcr=0x%x, INB=0x%x, "
		"dbg_val:0x%lx\n",
		__func__, data->line, data->uart_reg_arr[11], data->uart_reg_arr[12],
		data->uart_reg_arr[13], data->uart_reg_arr[14], data->uart_reg_arr[15],
		data->uart_reg_arr[16], data->uart_reg_arr[17], data->uart_reg_arr[18],
		data->uart_reg_arr[19], data->uart_reg_arr[22], data->uart_reg_arr[23],
		data->uart_reg_arr[21], data->uart_reg_arr[20], data->uart_reg_arr[28],
		data->uart_reg_arr[31], data->trx_dbg_value);

	pr_info("[%s][line:%d] end   db0=0x%x,db1=0x%x,db2=0x%x,db3=0x%x,db4=0x%x,db5=0x%x,db6=0x%x,"
		"db7=0x%x,db8=0x%x,lsr=0x%x,dma_en=0x%x,iir=0x%x,ier=0x%x,fcr=0x%x,INB=0x%x,"
		"dbg_val:0x%lx\n",
		__func__, data->line, uart_dbg_reg[11], uart_dbg_reg[12], uart_dbg_reg[13],
		uart_dbg_reg[14], uart_dbg_reg[15], uart_dbg_reg[16], uart_dbg_reg[17],
		uart_dbg_reg[18], uart_dbg_reg[19], uart_dbg_reg[22], uart_dbg_reg[23],
		uart_dbg_reg[21], uart_dbg_reg[20], uart_dbg_reg[28], uart_dbg_reg[31],
		data->trx_dbg_value);

	if (data->support_hub && uarthub_drv_cbs.debug_dump_tx_rx_count)
		uarthub_drv_cbs.debug_dump_tx_rx_count("mtk8250_uarthub", DUMP1);

#ifdef CONFIG_SERIAL_8250_DMA
	mutex_lock(&data->uart_mutex);
	if (!up->dma || !up->dma->rxchan ||
		!up->dma->txchan) {
		pr_info("[%s] para error. up->dma,rx,tx is NULL\n", __func__);
		mutex_unlock(&data->uart_mutex);
		return;
	}

	if (data->support_wakeup) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(true);
		#endif
	}
	mtk8250_uart_apdma_end_record(up->dma->rxchan);
	mtk8250_uart_apdma_end_record(up->dma->txchan);
	if (data->log_parse_en) {
		#if defined(KERNEL_mtk_uart_apdma_is_parse_dbg)
		tx_is_parsed = mtk_uart_apdma_is_parse_dbg(up->dma->txchan);
		rx_is_parsed = mtk_uart_apdma_is_parse_dbg(up->dma->rxchan);
		#endif

		/*
		 * uart debug8[3]: swtxdis(0x1: receive oxff; 0x0: receive xon)
		 * uart lsr[3]: framing error bit
		 * XOFF is considerd abnormal only when it is continuously 1.
		 * A framing error is considered an exception if it occurs once.
		 */
		data->extra_sta.xoff_dect &= (uart_dbg_reg[19] & 0x8);
		data->extra_sta.xoff_cnt += (uart_dbg_reg[19] & 0x8);
		data->extra_sta.frame_err |= (uart_dbg_reg[22] & 0x8);

		work_sta = mtk8250_uart_get_tty_work_sta(up);
		if (work_sta == 1)
			data->extra_sta.wq_sys++;
		else if (work_sta > 1 && work_sta <= 3)
			data->extra_sta.wq_user++;

		data->extra_sta.tx_running += (up->dma->tx_running);

		if (tx_is_parsed == 1  || rx_is_parsed == 1)
			mtk8250_uart_record_parse(up, uart_dbg_reg);
	}
	if (data->support_wakeup) {
		mtk8250_uart_reg_debug_dump(tty,"debug-uart");
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(false);
		#endif
	}
	mutex_unlock(&data->uart_mutex);
#endif
}
EXPORT_SYMBOL(mtk8250_uart_end_record);

int mtk8250_uart_hub_get_host_fw_own_status(void)
{
	if (uarthub_drv_cbs.get_host_set_fw_own_status)
		return uarthub_drv_cbs.get_host_set_fw_own_status();
	return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_host_fw_own_status);

int mtk8250_uart_hub_reset_flow_ctrl(void)
{
	if (uarthub_drv_cbs.reset_flow_control)
		return uarthub_drv_cbs.reset_flow_control();
	return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_reset_flow_ctrl);

int mtk8250_uart_hub_get_host_wakeup_status(void)
{
	if (uarthub_drv_cbs.get_host_wakeup_status)
		return uarthub_drv_cbs.get_host_wakeup_status();
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_host_wakeup_status);

static int mtk8250_uart_polling_resume_state(void)
{
	int polling_cnt = UART_POLLING_RESUME_CNT;

	if(!hub_uart_data) {
		pr_info("[%s] polling fail: mtk8250_data is null!\n",__func__);
		return -EFAULT;
	}

	while(polling_cnt) {
		if(atomic_read(&hub_uart_data->uart_state) != MTK_UART_SUSPENDING)
			break;

		usleep_range(1000,1500);
		polling_cnt--;
	}
	if(polling_cnt == 0) {
		pr_info("[%s] polling resume state timeout,cnt:%d\n",__func__,polling_cnt);
		return -UART_POLLING_FAIL;
	}
	return 0;
}

static bool is_dma_ready(struct uart_8250_port *up, struct mtk8250_uart_info *uart_reg)
{
	if (!up || !uart_reg)
		return false;

	uart_reg->rx_remain[0] = serial_in(up, MTK_UART_DEBUG7);
	uart_reg->db5[0] = serial_in(up, MTK_UART_DEBUG5);
	if(uart_reg->rx_remain[0] & 0x3F) {
		mdelay(2);
		uart_reg->rx_remain[1] = serial_in(up, MTK_UART_DEBUG7);
		uart_reg->db5[1] = serial_in(up, MTK_UART_DEBUG5);
		if (uart_reg->rx_remain[1] & 0x3F) {
			mdelay(3);
			uart_reg->rx_remain[2] = serial_in(up, MTK_UART_DEBUG7);
			uart_reg->db5[2] = serial_in(up, MTK_UART_DEBUG5);
			mdelay(7);
			uart_reg->rx_remain[3] = serial_in(up, MTK_UART_DEBUG7);
			uart_reg->db5[3] = serial_in(up, MTK_UART_DEBUG5);
			if ((uart_reg->rx_remain[2] & 0x3F) &&
				(uart_reg->rx_remain[3] & 0x3F))
				pr_info("[%s], data[0x%x]\n",__func__, serial_in(up, UART_RX));
		}
	}
	return true;
}

int mtk8250_uart_hub_dev0_set_tx_request(struct tty_struct *tty)
{
	int ret  = 0;
	u32 uart_fcr = 0;
	u32 rx_state = 0;
	struct uart_8250_port *up = NULL;
	u32 xoff = 0;
	struct mtk8250_uart_info reg_dump = {{0},{0}};

	if (uarthub_drv_cbs.dev0_set_tx_request){
		if (hub_uart_data != NULL && hub_uart_data->support_wakeup) {
			mutex_lock(&hub_uart_data->clk_mutex);
			if (atomic_read(&hub_uart_data->wakeup_state) == 0) {
				/* clear wakeup */
				mtk8250_set_wakeup_irq(hub_uart_data, false);
				/*set rx res*/
				#if defined(KERNEL_mtk_uart_set_rx_res_status)
					KERNEL_mtk_uart_set_rx_res_status(1);
				#endif
				/* polling fail error handler */
				if (atomic_read(&hub_uart_data->errflag_state) == 1) {
					pr_info("%s:no need enable apdma clk in set tx request flow\n",
						__func__);
					atomic_set(&hub_uart_data->errflag_state, 0);
				} else {
					if(hub_uart_data->apdma_peri_cg_addr != NULL)
						readl(hub_uart_data->apdma_peri_cg_addr);
					up = mtk8250_get_up_from_tty(tty);
					if(up) {
						uart_reg_debug2_buf[32]
								= serial_in(up,MTK_UART_DEBUG5);
						uart_reg_debug2_buf[33]
								= serial_in(up,MTK_UART_DEBUG6);
						uart_reg_debug2_buf[34]
								= serial_in(up,MTK_UART_DEBUG7);
						uart_reg_debug2_buf[35]
								= serial_in(up,MTK_UART_DEBUG8);
					}
					/* enable apdma clk */
					#if defined(KERNEL_mtk_uart_set_apdma_clk)
					KERNEL_mtk_uart_set_apdma_clk(true);
					#endif
					/* make sure clock ready */
					mb();
					udelay(80);
					if (up) {
						/*modify INB word*/
						serial_out(up, MTK_UART_FEATURE_SEL, 1);
						xoff = serial_in(up, MTK_UART_XOFF1);
						serial_out(up, MTK_UART_INB_WORD, xoff);
						serial_out(up, MTK_UART_FEATURE_SEL, 0);
						/* modify rx threshold*/
						uart_fcr = serial_in(up, MTK_UART_FCR_RD);
						if (hub_uart_data->support_rtff && ((uart_fcr
						& UART_FCR_R_TRIG_MASK) != UART_FCR_R_TRIG_11))
							mtk8250_set_rx_threshold(up,
							UART_FCR_R_TRIG_11, RXTRIG_THRESHOLD);
					}
					mtk8250_uart_start_record_dbg(tty,1);
					#if defined(KERNEL_mtk_uart_apdma_enable_vff)
						KERNEL_mtk_uart_apdma_enable_vff(true);
					#endif
				}
				#if defined(KERNEL_mtk_uart_get_apdma_rx_state)
					rx_state = KERNEL_mtk_uart_get_apdma_rx_state();
					if(!rx_state) {
						/*unmask dma irq*/
						#if defined(KERNEL_mtk_uart_set_apdma_rx_irq)
						KERNEL_mtk_uart_set_apdma_rx_irq(true);
						#endif
					}
				#endif

				if(!is_dma_ready(up, &reg_dump))
					pr_info("[warning]%s: is_dma_ready up/reg_dump is null !!\n",__func__);

				atomic_set(&hub_uart_data->wakeup_state, 1);
				pr_info("[%s]: atomic_set wakeup_state 1,rx_state[%d], INB[0x%x]\n"
					, __func__, rx_state, xoff);
			}
			mutex_unlock(&hub_uart_data->clk_mutex);
		}

		ret = uarthub_drv_cbs.dev0_set_tx_request();
		if (ret) {
			pr_info("[%s]dev0_set_tx_request error. ret is %d\n",
				__func__, ret);
			goto exit;
		}
		ret = mtk8250_uart_polling_resume_state();
		if(ret) {
			pr_info("[%s]uart poling resume state error. ret is %d\n",
				__func__, ret);
			goto exit;
		}
		/*set tx res*/
		#if defined(KERNEL_mtk_uart_set_tx_res_status)
			KERNEL_mtk_uart_set_tx_res_status(1);
		#endif
exit:
		return ret;
	} else
		return ret;
}
EXPORT_SYMBOL(mtk8250_uart_hub_dev0_set_tx_request);

int mtk8250_uart_hub_dev0_set_rx_request(void)
{
	if (uarthub_drv_cbs.dev0_set_rx_request)
		return uarthub_drv_cbs.dev0_set_rx_request();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_dev0_set_rx_request);

int mtk8250_uart_hub_dev0_clear_tx_request(void)
{
	if (uarthub_drv_cbs.dev0_clear_tx_request)
		return uarthub_drv_cbs.dev0_clear_tx_request();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_dev0_clear_tx_request);

void mtk8250_set_runtime_active_status(struct tty_struct *tty)
{
	struct uart_state *state;
	struct uart_port *port;
	struct serial_port_device *port_dev;

	if (!tty) {
		pr_info("[%s] tty is null\n", __func__);
		return;
	}

	state = tty->driver_data;
	if (!state) {
		pr_info("[%s] state is null\n", __func__);
		return;
	}

	port = state->uart_port;
	if (!port) {
		pr_info("[%s] port is null\n", __func__);
		return;
	}

	port_dev = port->port_dev;
	if (!port_dev) {
		pr_info("[%s] port_dev is null\n", __func__);
		return;
	}

	port_dev->dev.power.runtime_status = RPM_ACTIVE;
}
EXPORT_SYMBOL(mtk8250_set_runtime_active_status);

/*status: true: skip terminate_all flow,only run flush action*/
void mtk8250_set_flush_flag(struct tty_struct *tty, bool status)
{
	/* BT repo co-branch, this function is not used, avoid BT build error */
	return;
}
EXPORT_SYMBOL(mtk8250_set_flush_flag);

static int mtk8250_polling_rx_handle_complete(u32 count)
{
	int dma_state = 0;
	bool dma_flag_state = false;
	u64 polling_start_time = 0;
	u64 polling_end_time = 0;
	int ret = 0;

	polling_start_time = sched_clock();
	while (count) {
	#if defined(KERNEL_mtk_uart_get_apdma_handler_state)
		dma_flag_state = KERNEL_mtk_uart_get_apdma_handler_state();
	#endif
	#if defined(KERNEL_mtk_uart_get_apdma_rx_state)
		dma_state = KERNEL_mtk_uart_get_apdma_rx_state();
	#endif
		if (dma_state != 0 || dma_flag_state) {
			usleep_range(1000, 1500);
			count--;
		} else {
			break;
		}
	}
	polling_end_time = sched_clock();
	if (count == 0) {
		pr_info("%s: Error: dma_state[%d], polling_time[%lld]!!\n",
			 __func__, dma_state,
			 polling_end_time - polling_start_time);
		ret = -1;
	}
	return ret;
}

int mtk8250_uart_hub_dev0_clear_rx_request(struct tty_struct *tty)
{
	int ret = 0;
	int count = DMA_RX_POLLING_CNT;
	int dma_tx_state = 0;
	int dma_rx_state = 0;
	struct uart_8250_port *up = NULL;

	if (uarthub_drv_cbs.dev0_clear_rx_request) {
		if (hub_uart_data != NULL && hub_uart_data->support_wakeup == 0)
			/*clear ap uart*/
			mtk8250_clear_wakeup();

		/*set tx res*/
		#if defined(KERNEL_mtk_uart_set_tx_res_status)
			KERNEL_mtk_uart_set_tx_res_status(0);
		#endif

	if (hub_uart_data != NULL && hub_uart_data->support_wakeup == 1) {
		/*avoid multi call*/
		if (atomic_read(&hub_uart_data->wakeup_state) == 0) {
			pr_info("%s is already done!\n", __func__);
			ret = -1;
			goto exit;
		}
		/*polling tx dma finish*/
		#if defined(KERNEL_mtk_uart_apdma_polling_tx_finish)
		dma_tx_state = KERNEL_mtk_uart_apdma_polling_tx_finish();
		if (dma_tx_state)
			pr_info("%s polling tx fail but still run the clear rx flow!\n", __func__);
		#endif
	}

		/*polling tx fifo empty*/
		mtk8250_polling_tx_fifo_empty(tty);

		ret = uarthub_drv_cbs.dev0_clear_rx_request();
		if (ret) {
			pr_info("%s failed\n", __func__);
			goto exit;
		}
		/*set rx res*/
		#if defined(KERNEL_mtk_uart_set_rx_res_status)
			KERNEL_mtk_uart_set_rx_res_status(0);
		#endif

		if (hub_uart_data != NULL && hub_uart_data->support_wakeup == 1) {
			mutex_lock(&hub_uart_data->clk_mutex);
			atomic_set(&hub_uart_data->wakeup_state, 0);
			/*clear uart wakeup status and enable wakeup*/
			mtk8250_set_wakeup_irq(hub_uart_data, true);
			/*mask dma irq*/
			#if defined(KERNEL_mtk_uart_set_apdma_rx_irq)
				KERNEL_mtk_uart_set_apdma_rx_irq(false);
			#endif
			/*polling existed apdma request util finish*/
			#if defined(KERNEL_mtk_uart_apdma_polling_rx_finish)
				KERNEL_mtk_uart_apdma_polling_rx_finish();
			#endif
			/*polling check dma rx complete*/
			dma_rx_state = mtk8250_polling_rx_handle_complete(count);
			/*polling fail error handler*/
			if (dma_rx_state || dma_tx_state) {
			/*set rx res status*/
			#if defined(KERNEL_mtk_uart_set_rx_res_status)
				KERNEL_mtk_uart_set_rx_res_status(1);
			#endif
				atomic_set(&hub_uart_data->errflag_state, 1);
			} else {
				/*stop VFF*/
				#if defined(KERNEL_mtk_uart_apdma_enable_vff)
				KERNEL_mtk_uart_apdma_enable_vff(false);
				#endif
				/*close apdma clk*/
				mtk8250_uart_start_record_dbg(tty,0);
				if (hub_uart_data->support_rtff) {
					up = mtk8250_get_up_from_tty(tty);
					if (up)
						mtk8250_set_rx_threshold(up, UART_FCR_R_TRIG_10, 0);
				}
				#if defined(KERNEL_mtk_uart_set_apdma_clk)
					KERNEL_mtk_uart_set_apdma_clk(false);
				#endif
			}
			mutex_unlock(&hub_uart_data->clk_mutex);
		}

exit:
		return ret;
	} else
		return ret;
}
EXPORT_SYMBOL(mtk8250_uart_hub_dev0_clear_rx_request);

int mtk8250_uart_hub_get_uart_cmm_rx_count(void)
{
	if (uarthub_drv_cbs.get_uart_cmm_rx_count)
		return uarthub_drv_cbs.get_uart_cmm_rx_count();
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_get_uart_cmm_rx_count);

int mtk8250_uart_hub_fifo_ctrl(int ctrl)
{
	if (uarthub_drv_cbs.md_adsp_fifo_ctrl)
		return uarthub_drv_cbs.md_adsp_fifo_ctrl(ctrl);
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_fifo_ctrl);

int mtk8250_uart_hub_assert_bit_ctrl(int ctrl)
{
	if (uarthub_drv_cbs.assert_state_ctrl)
		return uarthub_drv_cbs.assert_state_ctrl(ctrl);
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_assert_bit_ctrl);

int mtk8250_uart_hub_dump(void)
{
	if (uarthub_drv_cbs.dump_debug_info)
		return uarthub_drv_cbs.dump_debug_info();
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_dump);

int mtk8250_uart_hub_reset(void)
{
	if (uarthub_drv_cbs.sw_reset)
		return uarthub_drv_cbs.sw_reset();
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_reset);

int mtk8250_uart_hub_register_cb(UARTHUB_IRQ_CB irq_callback)
{
	if (uarthub_drv_cbs.irq_register_cb)
		return uarthub_drv_cbs.irq_register_cb(irq_callback);
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_register_cb);

int mtk8250_uart_hub_enable_bypass_mode(int bypass)
{
	if (uarthub_drv_cbs.bypass_mode_ctrl)
		return uarthub_drv_cbs.bypass_mode_ctrl(bypass);
	else
		return 0;
}
EXPORT_SYMBOL(mtk8250_uart_hub_enable_bypass_mode);

int mtk8250_uart_hub_set_request(struct tty_struct *tty)
{
	int ret  = 0;

	if (uarthub_drv_cbs.dev0_set_txrx_request) {

		ret = uarthub_drv_cbs.dev0_set_txrx_request();
		if (ret) {
			pr_info("[%s]dev0_set_txrx_request error. ret is %d\n",
				__func__, ret);
			goto exit;
		}

		/*clear uart tx fifo*/
		mtk8250_clear_fifo(tty);

exit:
		return ret;
	} else {
		return 0;
	}
}
EXPORT_SYMBOL(mtk8250_uart_hub_set_request);

int mtk8250_uart_hub_clear_request(void)
{
	/*clear ap uart*/
	mtk8250_clear_wakeup();

	if (uarthub_drv_cbs.dev0_clear_txrx_request)
		return uarthub_drv_cbs.dev0_clear_txrx_request();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_clear_request);

int mtk8250_uart_hub_is_assert(void)
{
	if (uarthub_drv_cbs.is_assert_state)
		return uarthub_drv_cbs.is_assert_state();
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_is_assert);

int mtk8250_uart_hub_is_ready(void)
{
	if (uarthub_drv_cbs.dev0_is_uarthub_ready)
		return uarthub_drv_cbs.dev0_is_uarthub_ready(NULL);
	else
		return -1;
}
EXPORT_SYMBOL(mtk8250_uart_hub_is_ready);

static void mtk_flip_buffer_push(struct tty_port *port, struct mtk8250_data *data)
{
	struct tty_bufhead *buf = &port->buf;

	//memory barrier
	smp_store_release(&buf->tail->commit, buf->tail->used);
	queue_work(data->uart_workqueue, &buf->work);
}

#ifdef CONFIG_SERIAL_8250_DMA
static void mtk8250_rx_dma(struct uart_8250_port *up);
static int mtk8250_uart_tx_dma(struct uart_8250_port *);

/*
 * validate_rx_dma_state - Validate uart port, DMA config, private data,
 *                          and RX shutdown status before processing DMA RX.
 *
 * On success, *dma_out, *data_out and *tty_port_out are populated and 0
 * is returned.  Returns -EINVAL for null-pointer errors, -ESHUTDOWN when
 * the RX path has been shut down (caller must return immediately without
 * restarting DMA).
 */
static int validate_rx_dma_state(struct uart_8250_port *up,
				  struct uart_8250_dma **dma_out,
				  struct mtk8250_data **data_out,
				  struct tty_port **tty_port_out)
{
	struct uart_8250_dma *dma;
	struct mtk8250_data  *data;

	/*
	 * Parameter validation - validate all necessary pointers at once
	 * Ensure all key components are valid to avoid null pointer access later
	 */
	if (!up || !up->port.state) {
		pr_err("%s: Invalid uart port or state\n", __func__);
		return -EINVAL;
	}
	dma = up->dma;
	if (!dma || !dma->rxchan) {
		pr_err("%s: Invalid DMA configuration\n", __func__);
		return -EINVAL;
	}
	data = up->port.private_data;
	if (!data) {
		pr_err("%s: Invalid private data\n", __func__);
		return -EINVAL;
	}

	/* Check RX status */
	if (data->rx_status == DMA_RX_SHUTDOWN) {
		pr_err("%s: rx shutdown\n", __func__);
	#if defined(KERNEL_mtk_uart_set_apdma_rx_state)
		if (data->support_hub && data->support_wakeup)
			KERNEL_mtk_uart_set_apdma_rx_state(false);
	#endif
		mtk8250_set_trx_fail_info(data, RX_THD_EXIT);
		return -ESHUTDOWN;
	}

	*dma_out      = dma;
	*data_out     = data;
	*tty_port_out = &up->port.state->port;
	return 0;
}

/*
 * copy_rx_data_to_tty - Copy data from the DMA RX buffer into the TTY flip
 *                        buffer, with up to 3 retries on partial copies.
 *
 * Handles the primary segment (rx_pos .. rx_pos+cnt) and, when a wrap-around
 * secondary segment exists, that segment too.  Updates data->rx_pos,
 * up->port.icount.rx, and calls mtk8250_uart_rx_setting().
 *
 * @cnt         primary byte count (may be < total when near end of ring)
 * @ret         in/out error-flag bitmask
 * @tty_avail   out: updated with tty_buffer_space_avail() on partial copy
 * @copied_sec  out: bytes copied in the secondary (wrap) segment
 *
 * Returns total bytes copied (primary + secondary).
 */
static int copy_rx_data_to_tty(struct uart_8250_port *up,
				struct uart_8250_dma *dma,
				struct mtk8250_data *data,
				struct tty_port *tty_port,
				int total, int *cnt, u32 idx,
				int *ret, u32 *tty_avail,
				int *copied_sec)
{
	u8 *ptr;
	int copied = 0;

	/* Validate buffer positions and adjust count */
	if ((data->rx_pos + *cnt) > dma->rx_size)
		*cnt = dma->rx_size - data->rx_pos;

	/* Verify DMA buffer validity */
	if (!dma->rx_buf) {
		*ret |= 1 << 2;
		mtk8250_set_trx_fail_info(data, RX_DMA_BUF_ERR);
		return 0;
	}
	ptr = (u8 *)(data->rx_pos + dma->rx_buf);

	/* Copy data to TTY buffer */
	copied = tty_insert_flip_string(tty_port, ptr, *cnt);
	if (copied < *cnt) {
		/* Retry up to 3 times if TTY buffer malloc failed */
		int retry = 0;
		int remaining = *cnt - copied;
		u8 *retry_ptr = ptr + copied;
		int retry_copied;

		while (retry < 3 && remaining > 0) {
			udelay(5);
			retry_copied = tty_insert_flip_string(tty_port, retry_ptr, remaining);
			copied    += retry_copied;
			remaining -= retry_copied;
			retry_ptr += retry_copied;
			retry++;
			if (remaining == 0)
				break;
		}
		if (copied < *cnt) {
			*ret |= 1 << 3;
			mtk8250_set_trx_fail_info(data, RX_DMA_PARTIAL_WARNING1);
			*tty_avail = tty_buffer_space_avail(tty_port);
		}
	}
	data->rx_pos += copied;

#ifdef CONFIG_UART_DATA_RECORD
	/* Record debug data */
	if (data->support_hub) {
		if (total <= UART_DUMP_BUF_LEN &&
		    *cnt <= sizeof(rx_record.rec[idx].rec_buf)) {
			memcpy(rx_record.rec[idx].rec_buf, ptr, *cnt);
		} else
			*ret |= 1 << 4;
	}
#endif

	/* Handle remaining data */
	if ((copied == *cnt) && (total > *cnt) && (dma->rx_buf)) {
		ptr = (u8 *)(dma->rx_buf);

#ifdef CONFIG_UART_DATA_RECORD
		/* Record debug information */
		if (data->support_hub) {
			if (total <= UART_DUMP_BUF_LEN &&
			    (*cnt + (total - *cnt)) <=
			    sizeof(rx_record.rec[idx].rec_buf)) {
				memcpy(rx_record.rec[idx].rec_buf + *cnt,
				       ptr, total - *cnt);
			} else
				*ret |= 1 << 5;
		}
#endif
		*cnt = total - *cnt;
		*copied_sec = tty_insert_flip_string(tty_port, ptr, *cnt);
		if (*copied_sec < *cnt) {
			/* Retry up to 3 times if TTY buffer malloc failed */
			int retry_sec = 0;
			int remaining_sec = *cnt - *copied_sec;
			u8 *retry_ptr_sec = ptr + *copied_sec;
			int retry_copied_sec;

			while (retry_sec < 3 && remaining_sec > 0) {
				udelay(5);
				retry_copied_sec = tty_insert_flip_string(tty_port,
								retry_ptr_sec, remaining_sec);
				*copied_sec    += retry_copied_sec;
				remaining_sec  -= retry_copied_sec;
				retry_ptr_sec  += retry_copied_sec;
				retry_sec++;
				if (remaining_sec == 0)
					break;
			}
			if (*copied_sec < *cnt) {
				*ret |= 1 << 6;
				mtk8250_set_trx_fail_info(data, RX_DMA_PARTIAL_WARNING2);
				*tty_avail = tty_buffer_space_avail(tty_port);
			}
		}
		data->rx_pos = *copied_sec;
		copied += *copied_sec;
	}

	/* Ensure all writes are completed */
	smp_wmb();
	/* Update statistics */
	up->port.icount.rx += copied;
	/* Handle copy failure cases */
	if (!copied) {
		*ret |= 1 << 7;
		mtk8250_set_trx_fail_info(data, RX_COPY_ERR);
	}

	/* Push data to TTY layer */
	if (data->support_hub)
		mtk_flip_buffer_push(tty_port, data);
	else
		tty_flip_buffer_push(tty_port);

	return copied;
}

static void mtk8250_dma_rx_complete(void *param)
{
	struct uart_8250_port *up = param;
	struct uart_8250_dma *dma = NULL;
	struct mtk8250_data *data = NULL;
	struct tty_port *tty_port = NULL;
	int copied = 0, total = 0, cnt = 0, copied_sec = 0;
	unsigned long flags = 0;
	u32 idx = 0, polling_cnt = TTY_BUF_POLLING_COUNT;
	struct dma_tx_state state;
	int ret = 0;
	u64 rx_start_time = 0, rx_end_time = 0;
	u32 tty_avail = 0xFFFF;

	/* Validate state - pointers and RX shutdown status */
	if (validate_rx_dma_state(up, &dma, &data, &tty_port) < 0)
		return;

	rx_start_time = sched_clock();

	if (data->support_hub && rx_record.rec_total) {
		/* first assign as last record idx */
		idx = (u32)((rx_record.rec_total - 1)
			% UART_DUMP_RECORE_NUM);
		while (polling_cnt) {
			if (!rx_record.rec[idx].r_copied)
				msleep(TTY_BUF_POLLING_INTERVAL);
			else
				break;
			polling_cnt--;
		}
	}

	spin_lock_irqsave(&up->port.lock, flags);

	/* Ensure data consistency */
	smp_rmb();
	/* Get DMA transfer status */
	dmaengine_tx_status(dma->rxchan, dma->rx_cookie, &state);

	total = dma->rx_size - state.residue;
	if (total <= 0 || total > dma->rx_size) {
		ret |= 1 << 0;
		mtk8250_set_trx_fail_info(data, RX_DMA_SIZE_ERR);
		goto err_unlock;
	}
	cnt = total;

	/* Get APDMA report */
	mtk8250_uart_get_apdma_rpt(dma->rxchan, &(data->rx_pos));
	/* Record initial debug information for this transaction */
	if (data->support_hub) {
		idx = (u32)(rx_record.rec_total % UART_DUMP_RECORE_NUM);
		rx_record.rec_total++;
		rx_record.rec[idx].trans_len = total;
		rx_record.rec[idx].start_time = rx_start_time;
		rx_record.rec[idx].r_rx_pos = data->rx_pos;
		if (current) {
			rx_record.rec[idx].cur_pid = current->pid;
			memcpy(rx_record.rec[idx].cur_comm, current->comm,
				min(sizeof(rx_record.rec[idx].cur_comm),
				sizeof(current->comm)));
		}
		rx_record.rec[idx].cur_comm[15] = 0;
		rx_record.rec[idx].cur_cpu = raw_smp_processor_id();
	}

	/* Validate buffer positions */
	if (data->rx_pos >= dma->rx_size) {
		ret |= 1 << 1;
		mtk8250_set_trx_fail_info(data, RX_POS_SIZE_ERR);
		goto err_unlock;
	}

	/* Copy RX data to TTY buffer */
	copied = copy_rx_data_to_tty(up, dma, data, tty_port,
				     total, &cnt, idx,
				     &ret, &tty_avail, &copied_sec);
	if (!copied && (ret & (1 << 2)))
		goto err_unlock;

	/* Update RX settings */
	mtk8250_uart_rx_setting(dma->rxchan, copied, total);

err_unlock:
	rx_end_time = sched_clock();
	if (data->support_hub) {
		rx_record.rec[idx].r_copied = copied;
		rx_record.rec[idx].tty_port_addr = (u64)tty_port;
		rx_record.rec[idx].end_time = rx_end_time;
	}

	/* Restart DMA reception */
	mtk8250_rx_dma(up);

#if defined(KERNEL_mtk_uart_set_apdma_rx_state)
	if (data->support_hub && data->support_wakeup)
		KERNEL_mtk_uart_set_apdma_rx_state(false);
#endif
	/* Release lock */
	spin_unlock_irqrestore(&up->port.lock, flags);

#ifdef CONFIG_UART_DATA_RECORD
	if (ret) {
		unsigned long start_ns, end_ns;

		start_ns = do_div(rx_start_time, 1000000000);
		end_ns = do_div(rx_end_time, 1000000000);
		pr_info("[%s] busid[%d] total[%d] s_time:[%5lu.%06lu] e_time:[%5lu.%06lu] "
			" copied[%d] copied_sec[%d] cnt[%d] tty_avail[0x%x] dbf_value[0x%x] \n",
			__func__, data->line, total, (unsigned long)rx_start_time,
			start_ns / 1000, (unsigned long)rx_end_time,
			end_ns / 1000, copied, copied_sec, cnt,
			tty_avail, ret);
	}
#endif

	return;
}

static void mtk8250_rx_dma(struct uart_8250_port *up)
{
	struct uart_8250_dma *dma = up->dma;
	struct dma_async_tx_descriptor	*desc;

	desc = dmaengine_prep_slave_single(dma->rxchan, dma->rx_addr,
					   dma->rx_size, DMA_DEV_TO_MEM,
					   DMA_PREP_INTERRUPT | DMA_CTRL_ACK);
	if (!desc) {
		pr_err("failed to prepare rx slave single\n");
		return;
	}

	desc->callback = mtk8250_dma_rx_complete;
	desc->callback_param = up;

	dma->rx_cookie = dmaengine_submit(desc);

	dma_async_issue_pending(dma->rxchan);
}

static void mtk8250_uart_tx_complete(void *param)
{
	struct uart_8250_port	*p = param;
	struct uart_8250_dma	*dma = p->dma;
	struct tty_port		*tport = &p->port.state->port;
	unsigned long	flags;
	int		ret;

	dma_sync_single_for_cpu(dma->txchan->device->dev, dma->tx_addr,
		UART_XMIT_SIZE, DMA_TO_DEVICE);

	uart_port_lock_irqsave(&p->port, &flags);

	dma->tx_running = 0;

	uart_xmit_advance(&p->port, dma->tx_size);

	if (kfifo_len(&tport->xmit_fifo) < WAKEUP_CHARS)
		uart_write_wakeup(&p->port);

	ret = mtk8250_uart_tx_dma(p);
	if (ret || !dma->tx_running)
		serial8250_set_THRI(p);

	uart_port_unlock_irqrestore(&p->port, flags);
}

static int mtk8250_uart_tx_dma(struct uart_8250_port *p)
{
	struct uart_8250_dma *dma = p->dma;
	struct tty_port *tport = &p->port.state->port;
	struct dma_async_tx_descriptor *desc;
	struct uart_port *up = &p->port;
	struct scatterlist sg;
	struct mtk8250_data *data;
	int ret;

	if (up != NULL)
		data = up->private_data;

	if (dma->tx_running) {
		if (up->x_char) {
			dmaengine_pause(dma->txchan);
			uart_xchar_out(up, UART_TX);
			dmaengine_resume(dma->txchan);
		}
		mtk8250_set_trx_fail_info(data, TX_RUNTING_STATUS_ERR);
		return 0;
	} else if (up->x_char) {
		uart_xchar_out(up, UART_TX);
	}

	if (uart_tx_stopped(&p->port) || kfifo_is_empty(&tport->xmit_fifo)) {
		/* We have been called from __dma_tx_complete() */
		return 0;
	}

	serial8250_do_prepare_tx_dma(p);

	sg_init_table(&sg, 1);
	/* kfifo can do more than one sg, we don't (quite yet) */
	ret = kfifo_dma_out_prepare_mapped(&tport->xmit_fifo, &sg, 1,
			UART_XMIT_SIZE, dma->tx_addr);

	/* we already checked empty fifo above, so there should be something */
	if (WARN_ON_ONCE(ret != 1)) {
		mtk8250_set_trx_fail_info(data, TX_DMA_MAP_ERR);
		return 0;
	}

	dma->tx_size = sg_dma_len(&sg);

	desc = dmaengine_prep_slave_sg(dma->txchan, &sg, 1,
			DMA_MEM_TO_DEV,DMA_PREP_INTERRUPT | DMA_CTRL_ACK);
	if (!desc) {
		ret = -EBUSY;
		mtk8250_set_trx_fail_info(data, TX_DMA_EBUSY);
		goto err;
	}

	dma->tx_running = 1;
	desc->callback = mtk8250_uart_tx_complete;
	desc->callback_param = p;

	dma->tx_cookie = dmaengine_submit(desc);

	dma_sync_single_for_device(dma->txchan->device->dev, dma->tx_addr,
			UART_XMIT_SIZE, DMA_TO_DEVICE);

	dma_async_issue_pending(dma->txchan);
	serial8250_clear_THRI(p);
	dma->tx_err = 0;

	return 0;
err:
	dma->tx_err = 1;
	return ret;
}

static void mtk8250_dma_enable(struct uart_8250_port *up)
{
	struct uart_8250_dma *dma = up->dma;
	struct mtk8250_data *data = up->port.private_data;
	int lcr = serial_in(up, UART_LCR);
	u32 uart_fcr = 0;
	u32 uart_efr = 0;

	if (data->rx_status != DMA_RX_START)
		return;

	dma->rx_dma = mtk8250_uart_rx_dma;
	dma->tx_dma = mtk8250_uart_tx_dma;
	dma->rxconf.src_port_window_size = dma->rx_size;
	dma->rxconf.src_addr = dma->rx_addr;
	dma->txconf.dst_port_window_size = UART_XMIT_SIZE;
	dma->txconf.dst_addr = dma->tx_addr;

	/* disable UART FIFO */
	uart_fcr = serial_in(up, MTK_UART_FCR_RD);
	serial_out(up, MTK_UART_FEATURE_SEL, 1);
	uart_efr = serial_in(up, MTK_UART_EFR);
	serial_out(up, MTK_UART_EFR, uart_efr | UART_EFR_ECB);
	serial_out(up, UART_FCR, uart_fcr & (~UART_FCR_ENABLE_FIFO));

	/* enable DMA mode */
	serial_out(up, MTK_UART_DMA_EN,
		   MTK_UART_DMA_EN_RX | MTK_UART_DMA_EN_TX);

	/* enable UART FIFO */
	serial_out(up, UART_FCR, uart_fcr);
	serial_out(up, MTK_UART_EFR, uart_efr);
	serial_out(up, MTK_UART_FEATURE_SEL, 0);

	serial_out(up, UART_LCR, UART_LCR_CONF_MODE_B);
	serial_out(up, MTK_UART_EFR, UART_EFR_ECB);
	serial_out(up, UART_LCR, lcr);
	serial_out(up, UART_IER, 0);

	if (dmaengine_slave_config(dma->rxchan, &dma->rxconf) != 0)
		pr_err("failed to configure rx dma channel\n");
	if (dmaengine_slave_config(dma->txchan, &dma->txconf) != 0)
		pr_err("failed to configure tx dma channel\n");

	data->rx_status = DMA_RX_RUNNING;
	data->rx_pos = 0;
	mtk8250_rx_dma(up);
}

static bool mtk8250_dma_filter(struct dma_chan *chan, void *param)
{
	return false;
}
#endif

static int mtk8250_startup(struct uart_port *port)
{
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;

	if (!port)
		return -EINVAL;
	up = up_to_u8250p(port);
	if (!up)
		return -EINVAL;
	data = port->private_data;
	if (!data)
		return -EINVAL;
#ifdef CONFIG_SERIAL_8250_DMA
	/* disable DMA for console */
	if (uart_console(port))
		up->dma = NULL;

	if (!uart_console(port) && data->dma && !up->dma) {
		pr_info("[%s]: up->dma is null!!\n", __func__);
		up->dma = data->dma;
	}
	if (up->dma) {
		data->rx_status = DMA_RX_START;
		kfifo_reset(&port->state->port.xmit_fifo);
	}
#endif
	memset(&port->icount, 0, sizeof(port->icount));

	if (uarthub_drv_cbs.open) {
		if (data->support_hub) {
			mtk8250_reset_peri(up);
			mtk8250_debug_regs_dump(up, __func__);
			/*open UARTHUB*/
			uarthub_drv_cbs.open();
		}
	}
	return serial8250_do_startup(port);
}

static void mtk8250_shutdown(struct uart_port *port)
{
	int errflag_config = 0;
	struct uart_8250_port *up = NULL;
	struct mtk8250_data *data = NULL;

	if (!port)
		return;
	up = up_to_u8250p(port);
	if (!up)
		return;
	data = port->private_data;
	if (!data)
		return;
#ifdef CONFIG_SERIAL_8250_DMA
	if (up->dma)
		data->rx_status = DMA_RX_SHUTDOWN;
#endif

	mutex_lock(&data->uart_mutex);
	mutex_lock(&data->clk_mutex);
	errflag_config = 0;
	if (uarthub_drv_cbs.close) {
		if (data->support_hub == 1) {
			uarthub_drv_cbs.close();
			if (data->support_wakeup == 1) {
				mtk8250_set_wakeup_irq(data, true);
				/* polling fail error handler */
				if (atomic_read(&data->errflag_state) == 1) {
					pr_info("%s: disable apdma clk in shutdown flow\n",__func__);
					errflag_config = 1;
				}
			} else {
				mtk8250_clear_wakeup();
			}
		}
	}
	#if defined(KERNEL_mtk_uart_set_apdma_clk)
	if (data->support_hub)
		KERNEL_mtk_uart_set_apdma_clk(true);
	#endif
	serial8250_do_shutdown(port);
	#if defined(KERNEL_mtk_uart_set_apdma_clk)
	if (data->support_hub)
		KERNEL_mtk_uart_set_apdma_clk(false);
	#endif
	if (errflag_config) {
		#if defined(KERNEL_mtk_uart_set_apdma_clk)
		KERNEL_mtk_uart_set_apdma_clk(false);
		#endif
		atomic_set(&hub_uart_data->errflag_state, 0);
	}
	mutex_unlock(&data->clk_mutex);
	mutex_unlock(&data->uart_mutex);
	return;
}

static void mtk8250_disable_intrs(struct uart_8250_port *up, int mask)
{
	/* Port locked to synchronize UART_IER access against the console. */
	lockdep_assert_held_once(&up->port.lock);

	serial_out(up, UART_IER, serial_in(up, UART_IER) & (~mask));
}

static void mtk8250_enable_intrs(struct uart_8250_port *up, int mask)
{
	/* Port locked to synchronize UART_IER access against the console. */
	lockdep_assert_held_once(&up->port.lock);

	serial_out(up, UART_IER, serial_in(up, UART_IER) | mask);
}

static void mtk8250_set_flow_ctrl(struct uart_8250_port *up, int mode)
{
	struct uart_port *port = &up->port;

	/* Port locked to synchronize UART_IER access against the console. */
	lockdep_assert_held_once(&port->lock);
  
	serial_out(up, MTK_UART_FEATURE_SEL, 1);
	serial_out(up, MTK_UART_EFR, UART_EFR_ECB);
	serial_out(up, MTK_UART_FEATURE_SEL, 0);

	switch (mode) {
	case MTK_UART_FC_NONE:
		serial_out(up, MTK_UART_ESCAPE_DAT, MTK_UART_ESCAPE_CHAR);
		serial_out(up, MTK_UART_ESCAPE_EN, 0x00);
		serial_out(up, MTK_UART_FEATURE_SEL, 1);
		serial_out(up, MTK_UART_EFR, serial_in(up, MTK_UART_EFR) &
			(~(MTK_UART_EFR_HW_FC | MTK_UART_EFR_SW_FC_MASK)));
		serial_out(up, MTK_UART_FEATURE_SEL, 0);
		mtk8250_disable_intrs(up, MTK_UART_IER_XOFFI |
			MTK_UART_IER_RTSI | MTK_UART_IER_CTSI);
		break;

	case MTK_UART_FC_HW:
		serial_out(up, MTK_UART_ESCAPE_DAT, MTK_UART_ESCAPE_CHAR);
		serial_out(up, MTK_UART_ESCAPE_EN, 0x00);
		serial_out(up, UART_MCR, UART_MCR_RTS);
		serial_out(up, MTK_UART_FEATURE_SEL, 1);

		/*enable hw flow control*/
		serial_out(up, MTK_UART_EFR, MTK_UART_EFR_HW_FC |
			(serial_in(up, MTK_UART_EFR) &
			(~(MTK_UART_EFR_HW_FC | MTK_UART_EFR_SW_FC_MASK))));

		serial_out(up, MTK_UART_FEATURE_SEL, 0);
		mtk8250_disable_intrs(up, MTK_UART_IER_XOFFI);
		mtk8250_enable_intrs(up, MTK_UART_IER_CTSI | MTK_UART_IER_RTSI);
		break;

	case MTK_UART_FC_SW:	/*MTK software flow control */
		serial_out(up, MTK_UART_ESCAPE_DAT, MTK_UART_ESCAPE_CHAR);
		serial_out(up, MTK_UART_ESCAPE_EN, 0x01);
		serial_out(up, MTK_UART_FEATURE_SEL, 1);

		/*enable sw flow control */
		serial_out(up, MTK_UART_EFR, MTK_UART_EFR_XON1_XOFF1 |
			(serial_in(up, MTK_UART_EFR) &
			(~(MTK_UART_EFR_HW_FC | MTK_UART_EFR_SW_FC_MASK))));
		if ((port) && (port->state) && (port->state->port.tty) &&
			START_CHAR(port->state->port.tty) &&
			STOP_CHAR(port->state->port.tty)) {
			serial_out(up, MTK_UART_XON1,  START_CHAR(port->state->port.tty));
			serial_out(up, MTK_UART_XOFF1, STOP_CHAR(port->state->port.tty));
			serial_out(up, MTK_UART_XON2,  START_CHAR(port->state->port.tty));
			serial_out(up, MTK_UART_XOFF2, STOP_CHAR(port->state->port.tty));
			serial_out(up, MTK_UART_INB_WORD, STOP_CHAR(port->state->port.tty));
		} else {
			serial_out(up, MTK_UART_XON1,  MTK_UART_XON_CHAR);
			serial_out(up, MTK_UART_XOFF1, MTK_UART_XOFF_CHAR);
			serial_out(up, MTK_UART_XON2,  MTK_UART_XON_CHAR);
			serial_out(up, MTK_UART_XOFF2, MTK_UART_XOFF_CHAR);
			serial_out(up, MTK_UART_INB_WORD, MTK_UART_XOFF_CHAR);
		}
		serial_out(up, MTK_UART_FEATURE_SEL, 0);
		mtk8250_disable_intrs(up, MTK_UART_IER_CTSI|MTK_UART_IER_RTSI);
		break;
	default:
		break;
	}
}

static void
mtk8250_set_divisor(struct uart_port *port, u32 baud,
			u32 quot, u32 quot_frac)
{
	serial_port_out(port, MTK_UART_FEATURE_SEL, 1);
	serial_port_out(port, MTK_UART_DLL, quot & 0xff);
	serial_port_out(port, MTK_UART_DLH, (quot >> 8) & 0xff);
	serial_port_out(port, MTK_UART_FEATURE_SEL, 0);
}

static
void mtk8250_cal_baud_rate(struct uart_port *port, u32 speed)
{
	u32 fraction_L_mapping[] = {
		0, 0x10, 0x44, 0x92, 0x29, 0xAA, 0xB6, 0xDB, 0xEF, 0xFF, 0xFF
	};
	u32 fraction_M_mapping[] = {
		0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 3
	};
	struct mtk8250_data *data = NULL;
	u32 frac_idx = 0;
	unsigned long long divisor =0, high_speed_div = 0;
	unsigned long long sample_count = 0, sample_point = 0;
	unsigned long long fraction = 0, uartclk = 0;

	if(!port || !speed)
		return;
	data = port->private_data;
	if (!data)
		return;

	data->baud_rate = speed;
	uartclk = (unsigned long long )port->uartclk;
	if (speed >= 115200) {
		divisor = uartclk / speed;
		if (divisor <= 256)
			high_speed_div = 1;
		else
			high_speed_div = DIV_ROUND_UP_ULL(uartclk, 256 * speed);

		if (!high_speed_div)
			goto exit;

		sample_count = DIV_ROUND_DOWN_ULL(divisor, high_speed_div);
		if (!sample_count)
			goto exit;
		sample_count -= 1;
		if (sample_count < 1)
			sample_point = 0;
		else
			sample_point = DIV_ROUND_DOWN_ULL(sample_count, 2);

		fraction = ((uartclk * 1000)/speed/high_speed_div) - ((sample_count + 1)*1000);
		fraction = DIV_ROUND_CLOSEST_ULL(fraction, 100);
		/* Array index boundary protection and overflow check */
		if (fraction > U32_MAX)
			goto exit;
		frac_idx = (u32)fraction;
		if (frac_idx >= ARRAY_SIZE(fraction_L_mapping) || frac_idx >= ARRAY_SIZE(fraction_L_mapping))
			goto exit;
		if (sample_point > U32_MAX || sample_count > U32_MAX || high_speed_div > U32_MAX)
			goto exit;

		serial_port_out(port, MTK_UART_HIGHS, 0x3);
		serial_port_out(port, MTK_UART_SAMPLE_COUNT, (u32)sample_count);
		serial_port_out(port, MTK_UART_SAMPLE_POINT, (u32)sample_point);
		serial_port_out(port, MTK_UART_FRACDIV_L, fraction_L_mapping[fraction]);
		serial_port_out(port, MTK_UART_FRACDIV_M, fraction_M_mapping[fraction]);
	} else {
		high_speed_div = uart_get_divisor(port, speed);
		serial_port_out(port, MTK_UART_HIGHS, 0x0);
		serial_port_out(port, MTK_UART_SAMPLE_COUNT, 0x00);
		serial_port_out(port, MTK_UART_SAMPLE_POINT, 0xff);
		serial_port_out(port, MTK_UART_FRACDIV_L, 0x00);
		serial_port_out(port, MTK_UART_FRACDIV_M, 0x00);
	}
	mtk8250_set_divisor(port, speed, (u32)high_speed_div, (u32)fraction);

exit:
	return;
}

static void
mtk8250_set_termios(struct uart_port *port, struct ktermios *termios,
			const struct ktermios *old)
{
	struct uart_8250_port *up = up_to_u8250p(port);
	u32 baud = 0, uart_fcr = 0, uart_efr = 0, xoff = 0;
	unsigned long flags;
	int mode;
	struct mtk8250_data *data = port->private_data;

#ifdef CONFIG_SERIAL_8250_DMA
	if (up->dma) {
		if (uart_console(port)) {
			devm_kfree(up->port.dev, up->dma);
			up->dma = NULL;
		} else {
			if (data->support_wakeup) {
				#if defined(KERNEL_mtk_uart_set_apdma_clk)
				KERNEL_mtk_uart_set_apdma_clk(true);
				#endif
			}
			mtk8250_dma_enable(up);
			if (data->support_wakeup) {
				#if defined(KERNEL_mtk_uart_set_apdma_clk)
				KERNEL_mtk_uart_set_apdma_clk(false);
				#endif
			}
		}
	}
#endif

	/*
	 * Store the requested baud rate before calling the generic 8250
	 * set_termios method. Standard 8250 port expects bauds to be
	 * no higher than (uartclk / 16) so the baud will be clamped if it
	 * gets out of that bound. Mediatek 8250 port supports speed
	 * higher than that, therefore we'll get original baud rate back
	 * after calling the generic set_termios method and recalculate
	 * the speed later in this method.
	 */
	baud = tty_termios_baud_rate(termios);
	serial8250_do_set_termios(port, termios, NULL);
#ifdef CONFIG_SERIAL_8250_DMA
	if (up->dma) {
		if (!uart_console(port)) {
			u32 tmo = MAX_POLLING_CNT;
			u32 iir = 0;

			while (tmo--) {
				iir = serial_port_in(port, UART_IIR);
				if (iir & UART_IIR_NO_INT)
					break;
			}
			up->ier = 0;
			serial_port_out(port, UART_IER, 0x0);
		}
	}
#endif
	serial_out(up, MTK_UART_FEATURE_SEL, 1);
	xoff = serial_in(up, MTK_UART_XOFF1);
	serial_out(up, MTK_UART_INB_WORD, xoff);
	serial_out(up, MTK_UART_FEATURE_SEL, 0);
	if (data->support_hub && !data->support_rtff) {
		uart_fcr = serial_in(up, MTK_UART_FCR_RD);
		serial_out(up, MTK_UART_RXTRI_AD, RXTRIG_THRESHOLD);

		serial_out(up, MTK_UART_FEATURE_SEL, 1);
		uart_efr = serial_in(up, MTK_UART_EFR);
		serial_out(up, MTK_UART_EFR, uart_efr | UART_EFR_ECB);
		serial_out(up, UART_FCR, uart_fcr | UART_FCR_R_TRIG_11 | UART_FCR_ENABLE_FIFO);
		serial_out(up, MTK_UART_EFR, uart_efr);
		serial_out(up, MTK_UART_FEATURE_SEL, 0);
	}

	tty_termios_encode_baud_rate(termios, baud, baud);

	/*
	 * Mediatek UARTs use an extra highspeed register (MTK_UART_HIGHS)
	 *
	 * We need to recalcualte the quot register, as the claculation depends
	 * on the vaule in the highspeed register.
	 *
	 * Some baudrates are not supported by the chip, so we use the next
	 * lower rate supported and update termios c_flag.
	 *
	 * If highspeed register is set to 3, we need to specify sample count
	 * and sample point to increase accuracy. If not, we reset the
	 * registers to their default values.
	 */
	baud = uart_get_baud_rate(port, termios, old,
				  port->uartclk / 16 / UART_DIV_MAX,
				  port->uartclk);

	if (data->support_hub) {
		if (uarthub_drv_cbs.is_bypass_mode) {
			pr_info("support_hub, check if bypass mode\n");
			/*To check bypass mode or multi-host mode*/
			if (!uarthub_drv_cbs.is_bypass_mode()) {
				baud = data->hub_baud;
				if (uarthub_drv_cbs.config_internal_baud_rate)
					/*configure UARTHUB baud rate*/
					uarthub_drv_cbs.config_internal_baud_rate(0, baud);

				if (uarthub_drv_cbs.config_external_baud_rate)
					uarthub_drv_cbs.config_external_baud_rate(baud);
				pr_info("multi-host mode, update baudrate as 12M and update hub baudrate, baud:%d\n"
							, baud);
			}
		}
	}
	/*
	 * Ok, we're now changing the port state.  Do it with
	 * interrupts disabled.
	 */
	spin_lock_irqsave(&port->lock, flags);
	if (!baud)
		baud = MTK_UART_DEFAULT_BAUD; /* Default to a safe baud rate */
	/*
	 * Update the per-port timeout.
	 */
	uart_update_timeout(port, termios->c_cflag, baud);
	/* setting uart baudrate */
	mtk8250_cal_baud_rate(port, baud);
	/* setting uart flow control */
	if ((termios->c_cflag & CRTSCTS) && (!(termios->c_iflag & CRTSCTS)))
		mode = MTK_UART_FC_HW;
	else if (termios->c_iflag & CRTSCTS)
		mode = MTK_UART_FC_SW;
	else
		mode = MTK_UART_FC_NONE;

	mtk8250_set_flow_ctrl(up, mode);
#ifdef CONFIG_SERIAL_8250_DMA
	if (up->dma && (!uart_console(port)))
		serial_port_out(port, UART_IER, 0x0);
#endif

	if (uart_console(port))
		up->port.cons->cflag = termios->c_cflag;

	spin_unlock_irqrestore(&port->lock, flags);

	/* Don't rewrite B0 */
	if (tty_termios_baud_rate(termios))
		tty_termios_encode_baud_rate(termios, baud, baud);

	if (!uart_console(port))
		mtk8250_debug_regs_dump(up, __func__);
}

static int __maybe_unused mtk8250_runtime_suspend(struct device *dev)
{
	struct mtk8250_data *data = NULL;
	struct uart_8250_port *up = NULL;

	if (!dev) {
		pr_info("[%s]: invalid device pointer\n", __func__);
		return -EINVAL;
	}

	data = dev_get_drvdata(dev);
	if (!data) {
		dev_err(dev, "[%s]: invalid private data\n", __func__);
		return -EINVAL;
	}

	up = serial8250_get_port(data->line);
	if (!up) {
		dev_err(dev, "[%s]: invalid 8250_port\n", __func__);
		return -EINVAL;
	}

	/* UART whith UARTHUB support skip PM due to clk AO */
	if (data->support_hub)
		dev_dbg(dev, "[%s]:data->line[%d], skip disable clock\n",
			__func__, data->line);
	else {
		if (atomic_read(&data->register_sta) == MTK_UART_REGISTER_NON_ERR) {
			while
				(serial_in(up, MTK_UART_DEBUG0));
		} else
			dev_err(dev, "[%s]: find probe register err(%d), skip access reg\n",
				__func__ ,atomic_read(&data->register_sta));

		clk_disable_unprepare(data->bus_clk);
	}

	return 0;
}

static int __maybe_unused mtk8250_runtime_resume(struct device *dev)
{
	struct mtk8250_data *data = NULL;
	int ret = 0;

	if (!dev) {
		pr_info("[%s]: invalid device pointer\n", __func__);
		return -EINVAL;
	}

	data = dev_get_drvdata(dev);
	if (!data) {
		dev_err(dev, "[%s]: invalid private data\n", __func__);
		return -EINVAL;
	}

	if (data->support_hub) {
		dev_dbg(dev, "[%s]:data->line[%d], skip disable clock\n",
			__func__, data->line);
		return 0;
	}
	ret = clk_prepare_enable(data->bus_clk);

	return ret;
}

static void
mtk8250_do_pm(struct uart_port *port, u32 state, u32 old)
{
	int ret = 0;
	unsigned char efr = 0;
	struct uart_8250_port *up = NULL;

	if (!port)
		return;
	up = up_to_u8250p(port);
	if (!up)
		return;

	if (!state) {
		ret = pm_runtime_resume_and_get(port->dev);
		if (ret < 0) {
			dev_err(port->dev, "[%s]:  get sync fail ret[%d].\n",
				__func__, ret);
			return;
		}
	}

	if (up->capabilities & UART_CAP_SLEEP) {
		uart_port_lock_irq(&up->port);
		if (up->capabilities & UART_CAP_EFR) {
			serial_out(up, MTK_UART_FEATURE_SEL, 1);
			efr = serial_in(up, MTK_UART_EFR);
			serial_out(up, MTK_UART_EFR, UART_EFR_ECB);
			serial_out(up, MTK_UART_FEATURE_SEL, 0);
		}
		serial_out(up, UART_IER, (state != 0) ? UART_IERX_SLEEP : 0);
		if (up->capabilities & UART_CAP_EFR) {
			serial_out(up, MTK_UART_FEATURE_SEL, 1);
			serial_out(up, MTK_UART_EFR, efr);
			serial_out(up, MTK_UART_FEATURE_SEL, 0);
		}
		uart_port_unlock_irq(&up->port);
	}
	if (state) {
		pm_runtime_mark_last_busy(port->dev);
		pm_runtime_put_autosuspend(port->dev);
	}
}

static irqreturn_t wakeup_irq_handler_bottom_half(int irq, void *dev_id)
{
	struct platform_device *pdev = NULL;
	struct mtk8250_data *data = NULL;
	struct uart_8250_port *up = NULL;
	u64 wakeup_time[7] = {0};
	int rx_state,wakeup_cb_exists = 0;
	u32 uart_fcr = 0;
	u32 xoff;
	struct mtk8250_uart_info reg_dump = {{0},{0}};

	pdev= (struct platform_device *)dev_id;
	data = platform_get_drvdata(pdev);
	if (data != NULL)
		up = serial8250_get_port(data->line);

	if (!up || !up->dma) {
		pr_info("[%s] dma para is NULL\n", __func__);
		return IRQ_HANDLED;
	}

	wakeup_time[0] = sched_clock();
	mutex_lock(&data->clk_mutex);
	if (atomic_read(&data->wakeup_state) == 0) {
		wakeup_time[1] = sched_clock();
		if(data->mtk8250_wakeup_cb != NULL) {
			data->mtk8250_wakeup_cb(data->wakeup_param);
			wakeup_cb_exists = 1;
		}
		wakeup_time[2] = sched_clock();
		if (atomic_read(&data->uart_state) == MTK_UART_SUSPENDING) {
			/*clear uart wakeup status and enable wakeup*/
			mtk8250_set_wakeup_irq(hub_uart_data, true);
			pr_info("[%s] uart suspending\n", __func__);
			mutex_unlock(&data->clk_mutex);
			return IRQ_HANDLED;
		}
		/*set rx res state*/
		#if defined(KERNEL_mtk_uart_set_rx_res_status)
				KERNEL_mtk_uart_set_rx_res_status(1);
		#endif
		/*modify INB word*/
		serial_out(up, MTK_UART_FEATURE_SEL, 1);
		xoff = serial_in(up, MTK_UART_XOFF1);
		serial_out(up, MTK_UART_INB_WORD, xoff);
		serial_out(up, MTK_UART_FEATURE_SEL, 0);
		/* modify rx threshold*/
		if (data->support_rtff) {
			uart_fcr = serial_in(up, MTK_UART_FCR_RD);
			if ((uart_fcr & UART_FCR_R_TRIG_MASK) != UART_FCR_R_TRIG_11) {
				mtk8250_set_rx_threshold(up, UART_FCR_R_TRIG_11, RXTRIG_THRESHOLD);
			}
		}
		/*polling fail error handler*/
		if (atomic_read(&hub_uart_data->errflag_state) == 1) {
			pr_info("%s: no need enable apdma clk in wakeup flow\n",__func__);
			atomic_set(&hub_uart_data->errflag_state, 0);
		} else {
			/*open apdma clk*/
			#if defined(KERNEL_mtk_uart_set_apdma_clk)
			KERNEL_mtk_uart_set_apdma_clk(true);
			#endif
			/* make sure clock ready */
			mb();
			wakeup_time[3] = sched_clock();
			udelay(80);
			wakeup_time[4] = sched_clock();
			#if defined(KERNEL_mtk_uart_apdma_enable_vff)
			KERNEL_mtk_uart_apdma_enable_vff(true);
			#endif
		}
		#if defined(KERNEL_mtk_uart_get_apdma_rx_state)
			rx_state = KERNEL_mtk_uart_get_apdma_rx_state();
			if(!rx_state) {
				/*unmask dma irq*/
				#if defined(KERNEL_mtk_uart_set_apdma_rx_irq)
				KERNEL_mtk_uart_set_apdma_rx_irq(true);
				#endif
			}
		#endif
		wakeup_time[5] = sched_clock();
		/* polling dma ready */
		udelay(5);
		if(!is_dma_ready(up, &reg_dump))
			pr_info("[warning]%s: is_dma_ready up/reg_dump is null !!\n",__func__);

		atomic_set(&data->wakeup_state, 1);
		wakeup_time[6] = sched_clock();
		pr_info("[%s]: time[%lld %lld %lld %lld %lld]ns rx_state[%d]"
			"remain[0x%x 0x%x 0x%x 0x%x]"
			"db5[0x%x 0x%x 0x%x 0x%x]"
			" wakeup_callback_exists:%d\n"
			, __func__, wakeup_time[6] - wakeup_irq_time,
			wakeup_time[2] - wakeup_time[1],
			wakeup_time[4] - wakeup_time[3],
			wakeup_time[5] - wakeup_time[0],
			wakeup_time[6] - wakeup_time[5],
			rx_state, reg_dump.rx_remain[0],
			reg_dump.rx_remain[1],reg_dump.rx_remain[2],
			reg_dump.rx_remain[3], reg_dump.db5[0],
			reg_dump.db5[1], reg_dump.db5[2], reg_dump.db5[3],wakeup_cb_exists);
	}
	mutex_unlock(&data->clk_mutex);
	return IRQ_HANDLED;
}

static irqreturn_t wakeup_irq_handler(int irq, void *dev_id)
{
	struct platform_device *pdev = NULL;
	struct mtk8250_data *data = NULL;
	struct uart_8250_port *up = NULL;
	int ret = 0;

	pdev= (struct platform_device *)dev_id;
	data = platform_get_drvdata(pdev);
	wakeup_irq_time = sched_clock();
	if (data != NULL)
		up = serial8250_get_port(data->line);

	if (!up || !up->dma) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		ret = -EINVAL;
	}

	/*clear wakeup irq*/
	mtk8250_set_wakeup_irq(data, false);

	if (ret != 0)
		return IRQ_HANDLED;

	return IRQ_WAKE_THREAD;
}

static int mtk8250_wakeup_probe_of(struct platform_device *pdev, struct uart_port *port)
{
	struct mtk8250_data *data = NULL;
	int ret = 0;

	data = port->private_data;
	if (!data) {
		pr_info("[%s] para error. data is NULL\n", __func__);
		return -1;
	}

	/*get peri-wakeup info from dts*/
	ret = of_property_read_u32_index(pdev->dev.of_node,
		"peri-wakeup", 0, &data->peri_wakeup_info.addr);
	if (ret) {
		pr_notice("[%s] get peri-wakeup addr fail\n", __func__);
		return -1;
	}

	ret = of_property_read_u32_index(pdev->dev.of_node,
		"peri-wakeup", 1, &data->peri_wakeup_info.mask);
	if (ret) {
		pr_notice("[%s] get peri-wakeup_mask fail\n", __func__);
		return -1;
	}

	ret = of_property_read_u32_index(pdev->dev.of_node,
		"peri-wakeup", 2, &data->peri_wakeup_info.val);
	if (ret) {
		pr_notice("[%s] get peri-wakeup_value fail\n", __func__);
		return -1;
	}

	ret = of_property_read_u32_index(pdev->dev.of_node,
		"peri-wakeup", 3, &data->peri_wakeup_info.toggle);
	if (ret) {
		pr_notice("[%s] get peri-wakeup.toggle fail\n", __func__);
		return -1;
	}

	ret = of_property_read_u32_index(pdev->dev.of_node,
		"peri-wakeup-sta", 0, &data->peri_wakeup_info.addr_sta);
	if (ret) {
		pr_notice("[%s] get peri-wakeup-sta.addr-sta fail\n", __func__);
		return -1;
	}

	/*ioremap peri_remap_wakeup & peri_remap_wakeup_sta*/
	data->peri_wakeup_ctl = ioremap(data->peri_wakeup_info.addr, 0x10);
	if (!data->peri_wakeup_ctl) {
		pr_notice("[%s] peri_wakeup_ctl(%x) ioremap fail\n",
			__func__, data->peri_wakeup_info.addr);
		return -1;
	}

	data->peri_wakeup_sta = ioremap(data->peri_wakeup_info.addr_sta, 0x10);
	if (!data->peri_wakeup_sta) {
		pr_notice("[%s] peri_wakeup_sta(%x) ioremap fail\n",
			__func__, data->peri_wakeup_info.addr_sta);
		iounmap(data->peri_wakeup_ctl);
		return -1;
	}

	/*get wakeup irq id*/
	data->wakeup_irq = platform_get_irq(pdev, 1);
	if (data->wakeup_irq < 0) {
		pr_notice("[%s] wakeup_irq NULL!!\n", __func__);
		return 0;
	}
	/*disable wakeup irq*/
	UART_REG_WRITE(data->peri_wakeup_ctl,
		(UART_REG_READ(data->peri_wakeup_ctl) & (~data->peri_wakeup_info.toggle)));
	/*clear wakeup irq*/
	UART_REG_WRITE(data->peri_wakeup_ctl,
		((readl(data->peri_wakeup_ctl)
		& (~data->peri_wakeup_info.mask)) | data->peri_wakeup_info.val));

	UART_REG_WRITE(data->peri_wakeup_ctl,
		(readl(data->peri_wakeup_ctl) & (~data->peri_wakeup_info.mask)));

	ret = request_threaded_irq(data->wakeup_irq, wakeup_irq_handler,
			wakeup_irq_handler_bottom_half,
			IRQF_TRIGGER_NONE, KBUILD_MODNAME, pdev);
	if (ret) {
		pr_info("Request wakeup_irq[%d] failed rc = %d!", data->wakeup_irq, ret);
		return -1;
	}

	ret = enable_irq_wake(data->wakeup_irq);
	if (ret)
		pr_info("Enable wakeup_irq[%d] failed rc = %d!", data->wakeup_irq, ret);

	return 0;
}

static int mtk8250_probe_of(struct platform_device *pdev, struct uart_port *p,
			   struct mtk8250_data *data)
{
#ifdef CONFIG_SERIAL_8250_DMA
	int dmacnt;
#endif

	void __iomem *peri_remap_addr = NULL;
	u32 peri_addr = 0, peri_mask = 0, peri_val = 0;
	u32 log_parse_support[3] = {0};
	int index = -1;
	int uart_line = -1;
	int err;

	err = of_property_read_u32(pdev->dev.of_node, "uart-line", &uart_line);
	if (err < 0) {
		dev_info(&pdev->dev, "uart_line fail!!!\n");
	} else
		data->line = uart_line;

#if !IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
	data->uart_clk = devm_clk_get(&pdev->dev, "baud");
	if (IS_ERR(data->uart_clk)) {
		/*
		 * For compatibility with older device trees try unnamed
		 * clk when no baud clk can be found.
		 */
		data->uart_clk = devm_clk_get(&pdev->dev, NULL);
		if (IS_ERR(data->uart_clk)) {
			dev_warn(&pdev->dev, "Can't get uart clock\n");
			return PTR_ERR(data->uart_clk);
		}

		return 0;
	}

	data->bus_clk = devm_clk_get(&pdev->dev, "bus");
	if (IS_ERR(data->bus_clk))
		return PTR_ERR(data->bus_clk);
#endif
	data->dma = NULL;
	atomic_set(&data->uart_state, MTK_UART_DEFAULT);
	atomic_set(&data->errflag_state, 0);
#ifdef CONFIG_SERIAL_8250_DMA
	dmacnt = of_property_count_strings(pdev->dev.of_node, "dma-names");
	if (dmacnt == 2) {
		data->dma = devm_kzalloc(&pdev->dev, sizeof(*data->dma),
					 GFP_KERNEL);
		if (!data->dma)
			return -ENOMEM;

		data->dma->fn = mtk8250_dma_filter;
		data->dma->rx_size = MTK_UART_RX_SIZE;
		data->dma->rxconf.src_maxburst = MTK_UART_RX_TRIGGER;
		data->dma->txconf.dst_maxburst = MTK_UART_TX_TRIGGER;
	}
#endif

	if (data->support_hub) {
		index = of_property_read_u32_index(pdev->dev.of_node,
			"wakeup-irq-support", 0, &data->support_wakeup);
		if (index)
			pr_notice("[%s] get wakeup-irq-support fail\n", __func__);

		index = of_property_read_u32_index(pdev->dev.of_node,
			"rtff-support", 0, &data->support_rtff);
		if (index)
			pr_notice("[%s] get rtff-support fail\n", __func__);

		/*switch clock*/
		dev_info(&pdev->dev, "switch clock as 104M\n");
		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-clock-con", 0, &peri_addr);
		if (index) {
			pr_notice("[%s] get peri_addr fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-clock-con", 1, &peri_mask);
		if (index) {
			pr_notice("[%s] get peri-clock-con_mask fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-clock-con", 2, &peri_val);
		if (index) {
			pr_notice("[%s] get peri-clock-con_value fail\n", __func__);
			return -1;
		}

		peri_remap_addr = ioremap(peri_addr, 0x10);
		if (!peri_remap_addr) {
			pr_notice("[%s] peri_remap_addr(%x) ioremap fail\n", __func__, peri_addr);
			return -1;
		}
		UART_REG_WRITE(peri_remap_addr,
			((UART_REG_READ(peri_remap_addr) & (~peri_mask)) | peri_val));
		dev_info(&pdev->dev, "PERSYS set as 0x%x\n", (UART_REG_READ(peri_remap_addr)));

		/*parse baud*/
		index = of_property_read_u32_index(pdev->dev.of_node,
					"hub-baud", 0, &data->hub_baud);
		if (index) {
			pr_notice("[%s] get hub-baud fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
					"apdma-peri-cg", 0, &data->apdma_peri_cg);
		if (index)
			pr_notice("[%s] get apdma_peri_cg fail\n", __func__);
		else {
			data->apdma_peri_cg_addr = ioremap(data->apdma_peri_cg,0x10);
			if(!data->apdma_peri_cg_addr)
				pr_notice("[%s] apdma_peri_cg_addr(%x) ioremap fail\n",
						__func__, data->apdma_peri_cg);
			}

		if (data->support_wakeup == 0) {
			/*parse wakeup*/
			index = of_property_read_u32_index(pdev->dev.of_node,
				"peri-wakeup", 0, &peri_wakeup.addr);
			if (index) {
				pr_notice("[%s] get peri-wakeup addr fail\n", __func__);
				return -1;
			}

			index = of_property_read_u32_index(pdev->dev.of_node,
				"peri-wakeup", 1, &peri_wakeup.mask);
			if (index) {
				pr_notice("[%s] get peri-wakeup_mask fail\n", __func__);
				return -1;
			}

			index = of_property_read_u32_index(pdev->dev.of_node,
				"peri-wakeup", 2, &peri_wakeup.val);
			if (index) {
				pr_notice("[%s] get peri-wakeup_value fail\n", __func__);
				return -1;
			}

			index = of_property_read_u32_index(pdev->dev.of_node,
				"peri-wakeup", 3, &peri_wakeup.toggle);
			if (index) {
				pr_notice("[%s] get peri-wakeup.toggle fail\n", __func__);
				return -1;
			}

			index = of_property_read_u32_index(pdev->dev.of_node,
				"peri-wakeup-sta", 0, &peri_wakeup.addr_sta);
			if (index) {
				pr_notice("[%s] get peri-wakeup-sta.addr-sta fail\n", __func__);
				return -1;
			}
		} else {
			index = mtk8250_wakeup_probe_of(pdev, p);
			if (index) {
				pr_info("[%s] mtk8250_wakeup_probe_of fail!!\n", __func__);
				return -1;
			}
		}
		/*parse reset*/
		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-reset-set", 0, &peri_reset.addr_set);
		if (index) {
			pr_notice("[%s] get peri-reset-set.addr_set fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-reset-set", 1, &peri_reset.mask_set);
		if (index) {
			pr_notice("[%s] get peri-reset-set.mask_set fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-reset-set", 2, &peri_reset.val_set);
		if (index) {
			pr_notice("[%s] get peri-reset-set.val_set fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-reset-clr", 0, &peri_reset.addr_clr);
		if (index) {
			pr_notice("[%s] get peri-reset-clr.addr_clr fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-reset-clr", 1, &peri_reset.mask_clr);
		if (index) {
			pr_notice("[%s] get peri-reset-clr.mask_clr fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-reset-clr", 2, &peri_reset.val_clr);
		if (index) {
			pr_notice("[%s] get peri-reset-clr.val_clr fail\n", __func__);
			return -1;
		}

		index = of_property_read_u32_index(pdev->dev.of_node,
			"peri-reset", 0, &peri_reset.addr);
		if (index) {
			pr_notice("[%s] get peri-reset.addr fail\n", __func__);
			return -1;
		}
	}
	index = of_property_read_u32_array(pdev->dev.of_node, "log-parse-support", log_parse_support, 3);
	if (index) {
		data->log_parse_en = 0;
		data->tmo_cnt = 0;
		data->tmo = 0;
	} else {
		data->log_parse_en = log_parse_support[0];
		data->tmo_cnt = log_parse_support[1];
		data->tmo = log_parse_support[2];
	}

	return 0;
}

static int mtk8250_probe(struct platform_device *pdev)
{
	struct uart_8250_port uart = {}, *up = NULL;
	struct mtk8250_data *data;
	struct resource *regs;
	int irq, err;
	const struct mtk8250_comp *comp;

	irq = platform_get_irq(pdev, 0);
	if (irq < 0) {
		dev_err(&pdev->dev, "irq error[%d]\n", irq);
		return irq;
	}

	regs = platform_get_resource(pdev, IORESOURCE_MEM, 0);
	if (!regs) {
		dev_err(&pdev->dev, "no registers defined\n");
		return -EINVAL;
	}

	uart.port.membase = devm_ioremap(&pdev->dev, regs->start,
					 resource_size(regs));
	if (!uart.port.membase) {
		dev_err(&pdev->dev, "ioremap fail\n");
		return -ENOMEM;
	}

	data = devm_kzalloc(&pdev->dev, sizeof(*data), GFP_KERNEL);
	if (!data)
		return -ENOMEM;

	comp = of_device_get_match_data(&pdev->dev);
	if (!comp)
		data->support_hub = 0;
	else
		data->support_hub = comp->support_hub;

	mutex_init(&data->uart_mutex);
	mutex_init(&data->clk_mutex);

	uart.port.private_data = data;
	if (pdev->dev.of_node) {
		err = mtk8250_probe_of(pdev, &uart.port, data);
		if (err) {
			dev_err(&pdev->dev,"mtk8250_probe_of fail\n");
			return err;
		}
	} else {
		dev_err(&pdev->dev, "dev node is null\n");
		return -ENODEV;
	}

	if (data->support_hub && (!hub_uart_data))
		hub_uart_data = data;
	if ((data->support_hub) && (!data->uart_workqueue)) {
		data->uart_workqueue = alloc_workqueue("UART_RX_WQ", WQ_HIGHPRI | WQ_UNBOUND |
						WQ_MEM_RECLAIM, 1);
		if (!data->uart_workqueue) {
			pr_info("[%s]: Uart[%d] rx use tty default workqueue!\n",
				__func__, data->line);
			return -ENOMEM;
		}
	}

	atomic_set(&data->register_sta, MTK_UART_REGISTER_NON_ERR);
	spin_lock_init(&uart.port.lock);
	uart.port.mapbase = regs->start;
	uart.port.irq = irq;
	uart.port.pm = mtk8250_do_pm;
	uart.port.type = PORT_16550;
	uart.port.flags = UPF_BOOT_AUTOCONF | UPF_FIXED_PORT | UPF_NO_THRE_TEST;
	uart.port.dev = &pdev->dev;
	uart.port.iotype = UPIO_MEM32;
	uart.port.regshift = 2;
	uart.port.line = data->line;
	uart.port.shutdown = mtk8250_shutdown;
	uart.port.startup = mtk8250_startup;
	uart.port.set_termios = mtk8250_set_termios;
	uart.port.set_divisor = mtk8250_set_divisor;
	uart.port.uartclk = clk_get_rate(data->uart_clk);
#if IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
	uart.port.uartclk = MTK_UART_FPGA_CLK;
#endif
#ifdef CONFIG_SERIAL_8250_DMA
	if (data->dma)
		uart.dma = data->dma;
#endif
	if (data->support_wakeup)
		data->rx_wakeup_irq = platform_get_irq_optional(pdev, 2);
	else
		data->rx_wakeup_irq = platform_get_irq_optional(pdev, 1);

	platform_set_drvdata(pdev, data);
	if (data->support_hub) {
		if (clk_prepare_enable(data->bus_clk))
			dev_err(&pdev->dev,"[%s]: line[%d], CLk enable fail!!\n",
				__func__, data->line);
	}
	pm_runtime_enable(&pdev->dev);
	pm_runtime_use_autosuspend(&pdev->dev);
	pm_runtime_set_autosuspend_delay(&pdev->dev, 0);

	err = pm_runtime_resume_and_get(&pdev->dev);
	if (err) {
		dev_err(&pdev->dev, "[%s]: resume uart failed(%d)\n",
			__func__, err);
		atomic_set(&data->register_sta, MTK_UART_NOT_REGISTERED);
		goto err_pm_disable;
	}
	/* Disable Rate Fix function */
	writel(0x0, uart.port.membase +
			(MTK_UART_RATE_FIX << uart.port.regshift));

	err = serial8250_register_8250_port(&uart);
	if (err < 0) {
		dev_err(&pdev->dev, "[%s]: register 8250 port failed(%d)\n",
			__func__, err);
		atomic_set(&data->register_sta, MTK_UART_REGISTER_FAILED);
		goto err_exit;
	}

	up = serial8250_get_port(data->line);
	if (up != NULL && !data->support_hub)
		up->capabilities |= UART_CAP_RPM;

	pm_runtime_mark_last_busy(&pdev->dev);
	pm_runtime_put_autosuspend(&pdev->dev);

	dev_info(&pdev->dev, "err[%d] busid[%d] consys[%d] rtff[%d] baud[%d] wakeup[%d] "
		"log_en_tmo_cnt[%d %d %d]\n", err,
		data->line, data->support_hub, data->support_rtff,
		data->hub_baud, data->support_wakeup,
		data->log_parse_en, data->tmo_cnt, data->tmo);
	return 0;

err_exit:
	pm_runtime_mark_last_busy(&pdev->dev);
	pm_runtime_put_autosuspend(&pdev->dev);

err_pm_disable:
	pm_runtime_dont_use_autosuspend(&pdev->dev);
	pm_runtime_disable(&pdev->dev);

	return err;
}

static void mtk8250_remove(struct platform_device *pdev)
{
	struct mtk8250_data *data = NULL;
	int err = 0;

	data = platform_get_drvdata(pdev);
	if (!data) {
		dev_err(&pdev->dev, "[%s] private data is NULL!\n", __func__);
		return;
	}

	err = pm_runtime_resume_and_get(&pdev->dev);
	if (err) {
		dev_err(&pdev->dev, "[%s]:Failed(%d) to resume.\n", __func__, err);
		return;
	}

	if (data->support_hub == 1 && data->support_wakeup == 1) {
		if (data->peri_wakeup_ctl)
			iounmap(data->peri_wakeup_ctl);
		if (data->peri_wakeup_sta)
			iounmap(data->peri_wakeup_sta);
	}

	serial8250_unregister_port(data->line);
	pm_runtime_dont_use_autosuspend(&pdev->dev);
	pm_runtime_put_sync(&pdev->dev);
	pm_runtime_disable(&pdev->dev);
}


static int __maybe_unused mtk8250_suspend(struct device *dev)
{
	struct mtk8250_data *data = NULL;
	struct uart_8250_port *up = NULL;
	int irq = 0, err = 0;

	if (!dev) {
		pr_info("[%s] dev is NULL!\n", __func__);
		return -EINVAL;
	}

	data = dev_get_drvdata(dev);
	if (!data) {
		dev_err(dev, "[%s] private data is NULL!\n", __func__);
		return -EINVAL;
	}

	up = serial8250_get_port(data->line);
	if (!up) {
		dev_err(dev, "[%s] up is NULL!\n", __func__);
		return -EINVAL;
	}

	atomic_set(&data->uart_state, MTK_UART_SUSPENDING);
	serial8250_suspend_port(data->line);
	if (up && !uart_console(&up->port)) {
		err = pm_runtime_force_suspend(dev);
		if (err)
			dev_err(dev, "[%s] pm_runtime_force_suspend fail.ret=%d.\n",
				__func__, err);
	}
	pinctrl_pm_select_sleep_state(dev);
	irq = data->rx_wakeup_irq;
	if (irq >= 0) {
		err = enable_irq_wake(irq);
		if (err) {
			dev_err(dev,
				"failed to enable irq wake on IRQ %d: %d\n", irq, err);
			if (up && !uart_console(&up->port)) {
				err = pm_runtime_force_resume(dev);
				if (err)
					dev_err(dev, "[%s] pm_runtime_force_resume fail.ret=%d.\n",
						__func__, err);
			}
			pinctrl_pm_select_default_state(dev);
			serial8250_resume_port(data->line);
			return err;
		}
	}
	return 0;
}

static int __maybe_unused mtk8250_resume(struct device *dev)
{
	struct mtk8250_data *data = NULL;
	struct uart_8250_port *up = NULL;
	int irq = 0, err = 0;

	if (!dev) {
		pr_info("[%s] dev is NULL!\n", __func__);
		return -EINVAL;
	}

	data = dev_get_drvdata(dev);
	if (!data) {
		dev_err(dev, "[%s] private data is NULL!\n", __func__);
		return -EINVAL;
	}

	up = serial8250_get_port(data->line);
	if (!up) {
		dev_err(dev, "[%s] up is NULL!\n", __func__);
		return -EINVAL;
	}
	irq = data->rx_wakeup_irq;
	if (irq >= 0)
		disable_irq_wake(irq);
	pinctrl_pm_select_default_state(dev);
	if (up && !uart_console(&up->port)) {
		err = pm_runtime_force_resume(dev);
		if (err)
			dev_err(dev, "[%s] pm_runtime_force_resume fail.ret=%d.\n",
				__func__, err);
	}
	serial8250_resume_port(data->line);
	atomic_set(&data->uart_state, MTK_UART_RESUMED);

	return 0;
}

static const struct dev_pm_ops mtk8250_pm_ops = {
	SET_SYSTEM_SLEEP_PM_OPS(mtk8250_suspend, mtk8250_resume)
	SET_RUNTIME_PM_OPS(mtk8250_runtime_suspend, mtk8250_runtime_resume,
				NULL)
};

static const struct mtk8250_comp mt6985_comp = {
	.support_hub = 1
};

static const struct of_device_id mtk8250_of_match[] = {
	{ .compatible = "mediatek,mt6577-uart", .data = NULL },
	{ .compatible = "mediatek,mt6985-uart", .data = &mt6985_comp },
	{ /* Sentinel */ }
};
MODULE_DEVICE_TABLE(of, mtk8250_of_match);

static struct platform_driver mtk8250_platform_driver = {
	.driver = {
		.name		= "mt6577-uart",
		.pm		= &mtk8250_pm_ops,
		.of_match_table	= mtk8250_of_match,
	},
	.probe			= mtk8250_probe,
	.remove			= mtk8250_remove,
};
module_platform_driver(mtk8250_platform_driver);

#ifdef CONFIG_SERIAL_8250_CONSOLE
static int __init early_mtk8250_setup(struct earlycon_device *device,
					const char *options)
{
	if (!device->port.membase)
		return -ENODEV;

	device->port.iotype = UPIO_MEM32;
	device->port.regshift = 2;

#if IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
	device->port.uartclk = MTK_UART_FPGA_CLK;
	device->baud = MTK_UART_FPGA_BAUD;
#endif

	return early_serial8250_setup(device, NULL);
}

#if IS_ENABLED(CONFIG_FPGA_EARLY_PORTING)
EARLYCON_DECLARE(mtk8250, early_mtk8250_setup);
#endif

OF_EARLYCON_DECLARE(mtk8250, "mediatek,mt6577-uart", early_mtk8250_setup);
#endif

MODULE_AUTHOR("Matthias Brugger");
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Mediatek 8250 serial port driver");
