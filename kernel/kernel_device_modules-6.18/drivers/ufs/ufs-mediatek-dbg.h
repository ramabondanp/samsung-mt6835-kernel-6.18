/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2019 MediaTek Inc.
 */

#ifndef _UFS_MEDIATEK_DBG_H
#define _UFS_MEDIATEK_DBG_H

#if IS_ENABLED(CONFIG_SCSI_UFS_MEDIATEK_DBG)

#include <linux/device.h>
#include <linux/seq_file.h>
#include <linux/types.h>
#include <linux/ktime.h>
#include <mt-plat/aee.h>
#include "ufs-mediatek.h"

/*
 * snprintf may return a value of size or "more" to indicate
 * that the output was truncated, thus be careful of "more"
 * case.
 */
#define SPREAD_PRINTF(buff, size, evt, fmt, args...) \
do { \
	if (buff && size && *(size)) { \
		unsigned long var = snprintf(*(buff), *(size), fmt, ##args); \
		if (var > 0) { \
			if (var > *(size)) \
				var = *(size); \
			*(size) -= var; \
			*(buff) += var; \
		} \
	} \
	if (evt) \
		seq_printf(evt, fmt, ##args); \
	if (!buff && !evt) { \
		pr_info(fmt, ##args); \
	} \
} while (0)

enum ufsdbg_cmd_type {
	UFSDBG_CMD_LIST_DUMP    = 0,
	UFSDBG_PWR_MODE_DUMP    = 1,
	UFSDBG_HEALTH_DUMP      = 2,
	UFSDBG_CMD_LIST_ENABLE  = 3,
	UFSDBG_CMD_LIST_DISABLE = 4,
	UFSDBG_MPHY_DUMP        = 5,
	UFSDBG_UIC_ERR_INJECT   = 6,
	UFSDBG_UNKNOWN
};

enum ufsdbg_pm_state {
	UFSDBG_RUNTIME_SUSPEND,
	UFSDBG_RUNTIME_RESUME,
	UFSDBG_SYSTEM_SUSPEND,
	UFSDBG_SYSTEM_RESUME
};

/* clock scaling state  */
enum clk_scaling_state {
	CLKS_SCALE_DOWN,
	CLKS_SCALE_UP,
	CLKS_SCALE_UNKNOWN
};

enum cmd_hist_event {
	CMD_SEND		= 0,
	CMD_COMPLETED		= 1,
	CMD_DEV_SEND		= 2,
	CMD_DEV_COMPLETED	= 3,
	CMD_TM_SEND		= 4,
	CMD_TM_COMPLETED	= 5,
	CMD_TM_COMPLETED_ERR	= 6,
	CMD_UIC_SEND		= 7,
	CMD_UIC_CMPL_GENERAL	= 8,
	CMD_UIC_CMPL_PWR_CTRL	= 9,
	CMD_REG_TOGGLE		= 10,
	CMD_ABORTING		= 11,
	CMD_DI_FAIL		= 12,
	CMD_DEVICE_RESET	= 13,
	CMD_PERF_MODE		= 14,
	CMD_DEBUG_PROC		= 15,
	CMD_GENERIC		= 16,
	CMD_CLK_GATING		= 17,
	CMD_PM			= 18,
	CMD_CLK_SCALING		= 19,
	CMD_UNKNOWN
};

enum {
	UFS_MPHY_INIT = 0,
	UFS_MPHY_UIC,
	UFS_MPHY_UIC_LINE_RESET,
	UFS_MPHY_ERR,
	UFS_MPHY_DUMP,
	UFS_MPHY_STAGE_NUM
};

enum {
	IDX_NOPOUT = 0,
	IDX_NOPIN,
	IDX_CMD,
	IDX_RESP,
	IDX_DATAOUT,
	IDX_DATAIN,
	IDX_TMREQ,
	IDX_TMRESP,
	IDX_RTT,
	IDX_QUERYREQ,
	IDX_QUERYRESP,
	IDX_REJECT,
	IDX_AH8E,
	IDX_AH8X
};

/* DL Frame History related */
#define VENDOR_DL_RX_FRAME_HISTORY	0xD0B9
#define DL_RX_FRAME_INDEX_OFFSET	16
#define VENDOR_DL_RX_FRAME_INFO_0	0xD0BA
#define VENDOR_DL_RX_FRAME_INFO_1	0xD0BB

#define VENDOR_DL_TX_FRAME_HISTORY	0xD0BD
#define DL_TX_FRAME_INDEX_OFFSET	16
#define VENDOR_DL_TX_FRAME_INFO_0	0xD0BE
#define VENDOR_DL_TX_FRAME_INFO_1	0xD0BF

#define DL_FRAME_MAX		8
enum {
	TYPE_DATA = 0x1,
	TYPE_AFC =  0x2,
	TYPE_NAC =  0x3,
};
#define DL_TC_OFFSET		5
#define DL_PROMOTED_OFFSET	6
#define DL_CREQ_OFFSET		7
#define DL_RREQ_OFFSET		0

/* REG_UFS_MMIO_DBG_UIC_RESULT */
#define DBG_UIC_READY	BIT(4)
#define REG_UIC_RESULT	UFS_MASK(0xF, 0)

/* BER */
#define BER_RING_SIZE 16
#define BER_RING_PREV(idx) \
	(((idx) + BER_RING_SIZE - 1) % BER_RING_SIZE)

struct ufs_mtk_ber {
	/* Ring buffer data */
	u32 host_fec[BER_RING_SIZE];
	u64 host_rec[BER_RING_SIZE];
	u32 dev_fec[BER_RING_SIZE];
	u64 dev_rec[BER_RING_SIZE];

	/* For BER, storing mantissa/exponent pairs */
	u64 host_fec_m[BER_RING_SIZE];
	u32 host_fec_e[BER_RING_SIZE];
	u64 host_rec_m[BER_RING_SIZE];
	u32 host_rec_e[BER_RING_SIZE];
	u64 dev_fec_m[BER_RING_SIZE];
	u32 dev_fec_e[BER_RING_SIZE];
	u64 dev_rec_m[BER_RING_SIZE];
	u32 dev_rec_e[BER_RING_SIZE];

	/* Timestamp for each record */
	u64 timestamp[BER_RING_SIZE];

	int idx;
};

/* Re-adapt event history */
#define RE_ADAPT_RING_SIZE 8

struct ufs_mtk_re_adapt_rec {
	u64 timestamp[RE_ADAPT_RING_SIZE];	/* ktime_get_ns() */
	int t0[RE_ADAPT_RING_SIZE];		/* temp at G6 switch (mC) */
	int t1[RE_ADAPT_RING_SIZE];		/* current temp (mC) */
	int idx;
};

/* REG_UFS_PROBE - UFS Debug Probe */
enum {
	BSEL_CCU      = 0x01,
	BSEL_MRU      = 0x02,
	BSEL_DAU      = 0x03,
	BSEL_CIP      = 0x04,
	BSEL_SCS      = 0x05,
	BSEL_WDU      = 0x06,
	BSEL_WDC      = 0x07,
	BSEL_WDN      = 0x08,
	BSEL_RDU      = 0x09,
	BSEL_RDC      = 0x0A,
	BSEL_RDN      = 0x0B,
	BSEL_AXM      = 0x0C,
	BSEL_AXMR     = 0x0D,
	BSEL_AXMW     = 0x0E,
	BSEL_AW       = 0x0F,
	BSEL_DW       = 0x10,
	BSEL_UAU      = 0x11,
	BSEL_CPORT_TX = 0x12,
	BSEL_CPORT_RX = 0x13,
	BSEL_UNIPRO_0 = 0x14,
	BSEL_UNIPRO_1 = 0x15,
	BSEL_UNIPRO_2 = 0x16,
	BSEL_AES_ENC  = 0x17,
	BSEL_AES_DEC  = 0x18,
	BSEL_AES_CFG  = 0x19,
	BSEL_CQ       = 0x20,
	BSEL_SQ       = 0x21,
	BSEL_SQ_ARB   = 0x22,
	BSEL_SQ_PRI   = 0x23,
	BSEL_SQ_RR    = 0x24,
	BSEL_AR       = 0x25,
	BSEL_DR       = 0x26
};

struct tm_cmd_struct {
	u8 lun;
	u8 tag;
	u8 task_tag;
	u16 tm_func;
};

struct utp_cmd_struct {
	u8 opcode;
	u8 crypt_en;
	u8 crypt_keyslot;
	u16 tag;
	u32 doorbell;
	u32 intr;
	u32 hwq_id;
	int transfer_len;
	u64 lba;
};

struct dev_cmd_struct {
	u8 type;
	u8 opcode;
	u8 idn;
	u8 index;
	u8 selector;
	u16 tag;
	u32 hwq_id;
};

struct uic_cmd_struct {
	u8 cmd;
	u32 arg1;
	u32 arg2;
	u32 arg3;
};

struct clk_gating_event_struct {
	u8 state;
	u32 arg1;
	u32 arg2;
	u32 arg3;
};

struct clk_scaling_event_struct {
	u8 state;
	int err;
};

struct ufs_pm_struct {
	u8 state;
	int err;
	s64 time_us;
	int pwr_mode;
	int link_state;
};

struct cmd_hist_struct {
	u8 cpu;
	enum cmd_hist_event event;
	pid_t pid;
	u64 time;
	u64 duration;
	union {
		struct tm_cmd_struct tm;
		struct dev_cmd_struct dev;
		struct utp_cmd_struct utp;
		struct uic_cmd_struct uic;
		struct clk_gating_event_struct clk_gating;
		struct clk_scaling_event_struct clk_scaling;
		struct ufs_pm_struct pm;
	} cmd;
};

struct mon_struct {
	u32 offset;
	char name[16];
};

struct ufs_mtk_dbg {
	struct ufs_mtk_host *host;
	bool cmd_hist_initialized;
	bool cmd_hist_enabled;
	spinlock_t cmd_hist_lock;
	unsigned int cmd_hist_cnt;
	unsigned int cmd_hist_ptr;
	struct cmd_hist_struct *cmd_hist;
	char *ufs_aee_buffer;
	int ufs_abort_aee_count;
	ktime_t err_ktime;
	struct dentry *debugfs_root;
	struct ufs_mtk_ber *ber;
	spinlock_t ber_lock;
	struct ufs_mtk_re_adapt_rec *re_adapt_rec;
};

int ufs_mtk_dbg_tp_register(struct ufs_hba *hba);
void ufs_mtk_dbg_tp_unregister(struct ufs_hba *hba);
int ufs_mtk_dbg_register(struct ufs_hba *hba);
extern void ufs_mtk_dbg_dump(struct ufs_hba *hba, u32 latest_cnt);
void ufs_mtk_dbg_l2_dump(struct ufs_hba *hba);
void ufs_mtk_dbg_timeout_dump(struct ufs_hba *hba);
u32 ufs_mtk_dbg_probe_read(struct ufs_hba *hba, u8 byte_sel, u32 group_sel_reg,
			   u8 group_high, u8 group_low, u8 group);
int ufs_mtk_dbg_cmd_hist_enable(struct ufs_mtk_dbg *mdbg);
int ufs_mtk_dbg_cmd_hist_disable(struct ufs_mtk_dbg *mdbg);
void ufs_mtk_eh_abort(struct ufs_hba *hba, unsigned int tag);
void ufs_mtk_eh_err_cnt(struct ufs_hba *hba);
void ufs_mtk_eh_unipro_set_lpm(struct ufs_hba *hba, int ret);
void ufs_mtk_dbg_ber_work(struct work_struct *work);
void ufs_mtk_update_ber_record(struct ufs_hba *hba);
void ufs_mtk_dbg_record_re_adapt(struct ufs_hba *hba, int t0, int t1);
#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
#define ufs_mtk_aee_warning(string, args...)			\
	aee_kernel_warning_api(__FILE__, __LINE__,		\
		DB_OPT_FS_IO_LOG | DB_OPT_FTRACE, "ufs", string, ##args)
#endif

#else

#define ufs_mtk_dbg_tp_register(...)
#define ufs_mtk_dbg_tp_unregister(...)
#define ufs_mtk_aee_warning(...)
#define ufs_mtk_dbg_cmd_hist_disable(...)
#define ufs_mtk_dbg_dump(...)
#define ufs_mtk_dbg_l2_dump(...)
#define ufs_mtk_dbg_register(...)
#define ufs_mtk_eh_abort(...)
#define ufs_mtk_eh_err_cnt(...)
#define ufs_mtk_eh_unipro_set_lpm(...)
#define ufs_mtk_dbg_ber_work(...)
#define ufs_mtk_update_ber_record(...)
#define ufs_mtk_dbg_record_re_adapt(...)
#endif /* CONFIG_SCSI_UFS_MEDIATEK_DBG */

#if IS_ENABLED(CONFIG_MTK_UFS_DEBUG_BUILD)
void ufs_mtk_dbg_phy_enable(struct ufs_hba *hba);
void ufs_mtk_dbg_phy_hibern8_notify(struct ufs_hba *hba, enum uic_cmd_dme cmd,
				    enum ufs_notify_change_status status);
void ufs_mtk_dbg_phy_dump(struct ufs_hba *hba);
void ufs_mtk_dbg_phy_dump_work(struct work_struct *work);
void ufs_mtk_dbg_phy_trace(struct ufs_hba *hba, u8 stage);
void ufs_mtk_threaded_irq_dump(struct ufs_hba *hba);
void ufs_mtk_mon_dump(struct ufs_hba *hba);
void ufs_mtk_ahb_dump(struct ufs_hba *hba);
void ufs_mtk_axi_dump(struct ufs_hba *hba);
void ufs_mtk_pa_err_dump(struct ufs_hba *hba);
extern void ufs_mtk_check_bus_init(u32 ip_ver);
extern void ufs_mtk_check_bus_status(struct ufs_hba *hba, bool hang);
#else
#define ufs_mtk_dbg_phy_enable(...)
#define ufs_mtk_dbg_phy_hibern8_notify(...)
#define ufs_mtk_dbg_phy_dump(...)
#define ufs_mtk_dbg_phy_dump_work(...)
#define ufs_mtk_dbg_phy_trace(...)
#define ufs_mtk_threaded_irq_dump(...)
#define ufs_mtk_mon_dump(...)
#define ufs_mtk_ahb_dump(...)
#define ufs_mtk_axi_dump(...)
#define ufs_mtk_pa_err_dump(...)
#define ufs_mtk_check_bus_init(...)
#define ufs_mtk_check_bus_status(...)
#endif

#endif /* _UFS_MEDIATEK_DBG_H */

