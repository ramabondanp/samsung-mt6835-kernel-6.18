/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2019 MediaTek Inc.
 */

#ifndef _UFS_MEDIATEK_H
#define _UFS_MEDIATEK_H

#include <linux/bitops.h>
#include <linux/cdev.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/spinlock_types.h>
#include <linux/thermal.h>
#include <linux/workqueue.h>

#include <ufs/ufs.h>
#include <ufs/ufshcd.h>
#include <ufs/ufshci.h>

#include "ufs-mediatek-mbrain.h"
#include "ufs-mediatek-rpmb.h"

/*
 * MCQ define and struct
 */
#define UFSHCD_MAX_Q_NR 8
#define MTK_MCQ_INVALID_IRQ	0xFFFF

#define UFSHCD_ENABLE_MTK_MCQ_INTRS	\
				(UTP_TASK_REQ_COMPL | UFSHCD_ERROR_MASK)

/* REG_UFS_XOUFS_CTRL 0x140h */
#define CLOCK_WDP_EN            BIT(2)
#define CLOCK_AXI_EN            BIT(7)
#define HCE_DISABLE_WAIT        BIT(8)

/* REG_UFS_MMIO_OPT_CTRL_0 160h */
#define EHS_EN                  BIT(0)
#define PFM_IMPV                BIT(1)
#define MCQ_MULTI_INTR_EN       BIT(2)
#define MCQ_CMB_INTR_EN         BIT(3)
#define MCQ_AH8                 BIT(4)
#define MON_EN                  BIT(5)
#define MRTT_EN                 BIT(25)
#define RDN_PFM_IMPV_DIS        BIT(28)

#define MCQ_INTR_EN_MSK         (MCQ_MULTI_INTR_EN | MCQ_CMB_INTR_EN)

/*
 * Vendor specific UFSHCI Registers
 */
#define REG_UFS_SYS_THROTTLING      0xC0
#define REG_UFS_HCLK_DIVIDER        0xFC
#define REG_UFS_XOUFS_CTRL          0x140
#define REG_UFS_REFCLK_CTRL         0x144
#define REG_UFS_UFS_MMIO_OTSD_CTRL  0x14C
#define REG_UFS_MMIO_OPT_CTRL_0     0x160
#define REG_UFS_MMIO_OPT_CTRL_1     0x164
#define REG_UFS_MMIO_STS_0          0x170
#define REG_UFS_DESIGN_VERSION_ID   0x1B0
#define REG_UFS_MMIO_DBG_AHB        0x1C0
#define REG_UFS_MMIO_DBG_AHB_HADDR  0x1C4
#define REG_UFS_MMIO_DBG_AHB_HRDATA 0x1C8
#define REG_UFS_MMIO_DBG_AHB_HWDATA 0x1CC
#define REG_UFS_MMIO_DBG_NIT        0x1D0
#define REG_UFS_MMIO_DBG_NIT_RDATA  0x1D4
#define REG_UFS_MMIO_DBG_NIT_WDATA  0x1D8
#define REG_UFS_MMIO_DBG_UIC_CMD    0x1E0
#define REG_UFS_MMIO_DBG_UIC_ID     0x1E4
#define REG_UFS_MMIO_DBG_UIC_WR_VAL 0x1E8
#define REG_UFS_MMIO_DBG_UIC_RD_VAL 0x1EC
#define REG_UFS_MMIO_DBG_UIC_RESULT 0x1F0
#define REG_UFS_MMIO_DBG_AXIM       0x1FC
#define REG_UFS_MMIO_ADDR_MHCAP     0x200
#define REG_UFS_SQATTR_0            0x1600
#define REG_UFS_CQCFG_7             0x17F4
#define REG_UFS_EXTREG              0x2100
#define REG_UFS_MPHYCTRL            0x2200
#define REG_UFS_AXI_W_ULTRA_THR     0x220C
#define REG_UFS_MTK_IP_VER          0x2240
#define REG_UFS_MTK_OCS_ERR_STATUS  0x2244
#define REG_UFS_MTK_STATUS          0x2248
/* UPIU Monitor */
#define REG_UFS_NOPOUT_MON          0x2280
#define REG_UFS_NOPIN_MON           0x2284
#define REG_UFS_COMMAND_MON         0x2288
#define REG_UFS_RESP_MON            0x228C
#define REG_UFS_DATAOUT_MON         0x2290
#define REG_UFS_DATAIN_MON          0x2294
#define REG_UFS_TMREQ_MON           0x2298
#define REG_UFS_TMRESP_MON          0x229C
#define REG_UFS_RTT_MON             0x22A0
#define REG_UFS_QUERYREQ_MON        0x22A4
#define REG_UFS_QUERYRESP_MON       0x22A8
#define REG_UFS_REJECT_MON          0x22AC
#define REG_UFS_AH8E_MON            0x22B0
#define REG_UFS_AH8X_MON            0x22B4
/* Debug Signal */
#define REG_UFS_DEBUG_SEL           0x22C0
#define REG_UFS_MTK_SW_DBG          0x22C4
#define REG_UFS_PROBE               0x22C8
#define REG_UFS_AES_DEBUG_SEL       0x22CC
#define REG_UFS_DEBUG_SEL_B0        0x22D0
#define REG_UFS_DEBUG_SEL_B1        0x22D4
#define REG_UFS_DEBUG_SEL_B2        0x22D8
#define REG_UFS_DEBUG_SEL_B3        0x22DC
#define REG_UFS_MDBG_SEL_EXT_B0     0x22E0
#define REG_UFS_MDBG_SEL_EXT_B1     0x22E4
#define REG_UFS_MDBG_SEL_EXT_B2     0x22E8
#define REG_UFS_MDBG_SEL_EXT_B3     0x22EC
#define REG_UFS_DEBUG_MSEL_G0       0x22F0
#define REG_UFS_DEBUG_MSEL_G1       0x22F4
#define REG_UFS_DEBUG_MSEL_G2       0x22F8
#define REG_UFS_SQ_DBR_DBG          0x22FC
#define REG_UFS_SQ_DBR_DBG_1        0x2300
#define REG_UFS_ACT_STS             0x2304
/* Control Signal */
#define REG_UFS_MMIO_RSV_CTRL       0x2308
/* Debug Signal */
#define REG_UFS_SQ_DBR_DBG_2        0x2400
#define REG_UFS_SQ_DBR_DBG_3        0x2404
/* MCQ CQ/SQ */
#define REG_UFS_MTK_SQD             0x2800
#define REG_UFS_MTK_SQIS            0x2814
#define REG_UFS_MTK_CQD             0x281C
#define REG_UFS_MTK_CQIS            0x2824
#define REF_UFS_MTK_CQ7_IACR        0x297C

#define REG_UFS_MCQ_STRIDE          0x30

/*
 * Should define in unipro.h // TODO: remove
 */
#define PA_TXHSG1SYNCLENGTH         0x1552
#define PA_TXHSG2SYNCLENGTH         0x1554
#define PA_TXHSG3SYNCLENGTH         0x1556
#define PA_TFS_FECERRORCOUNT        0x15C3
#define PA_TFS_CRCERRORCOUNT        0x15C4
#define PA_TFS_FORMATERRORCOUNT     0x15C5
#define PA_TFS_RECERRORCOUNTL       0x15C6
#define PA_TFS_RECERRORCOUNTH       0x15C7
#define PA_TXHSG4SYNCLENGTH         0x15D0
#define PA_TXHSG5SYNCLENGTH         0x15D6

/*
 * Ref-clk control
 *
 * Values for register REG_UFS_REFCLK_CTRL
 */
#define REFCLK_RELEASE              0x0
#define REFCLK_REQUEST              BIT(0)
#define REFCLK_ACK                  BIT(1)

#define REFCLK_REQ_TIMEOUT_US       3000
#define REFCLK_DEFAULT_WAIT_US      32

/*
 * Other attributes
 */
#define VS_DEBUGCLOCKENABLE         0xD0A1
#define VS_SAVEPOWERCONTROL         0xD0A6
#define VS_UNIPROPOWERDOWNCONTROL   0xD0A8
#define VS_HSG6ALIGNDETECTION       0xD0AA

/*
 * Vendor specific link state
 */
enum {
	VS_LINK_DISABLED            = 0,
	VS_LINK_DOWN                = 1,
	VS_LINK_UP                  = 2,
	VS_LINK_HIBERN8             = 3,
	VS_LINK_LOST                = 4,
	VS_LINK_CFG                 = 5,
};

/*
 * Vendor specific host controller state
 */
enum {
	VS_HCE_RESET                = 0,
	VS_HCE_BASE                 = 1,
	VS_HCE_OOCPR_WAIT           = 2,
	VS_HCE_DME_RESET            = 3,
	VS_HCE_MIDDLE               = 4,
	VS_HCE_DME_ENABLE           = 5,
	VS_HCE_DEFAULTS             = 6,
	VS_HIB_IDLEEN               = 7,
	VS_HIB_ENTER                = 8,
	VS_HIB_ENTER_CONF           = 9,
	VS_HIB_MIDDLE               = 10,
	VS_HIB_WAITTIMER            = 11,
	VS_HIB_EXIT_CONF            = 12,
	VS_HIB_EXIT                 = 13,
	VS_DS_IDLEEN                = 14,
	VS_DS_ENTER                 = 15,
	VS_DS_CONF                  = 16,
	VS_DS_MIDDLE                = 17,
	VS_XOUFS_CKOFF              = 18,
	VS_XOUFS_MID                = 19,
	VS_XOUFS_CKON               = 20,
	VS_HCE_PRE_RESET            = 21
};

/*
 * Vendor specific reset control
 */
enum {
	SW_RST_TARGET_UFSHCI        = 0x1,
	SW_RST_TARGET_UNIPRO        = 0x2,
	SW_RST_TARGET_UFSCPT        = 0x4,
	SW_RST_TARGET_MPHY          = 0x8,
};

#define DOORBELL_CLR_TOUT_US		(1000 * 1000) /* 1 sec */

/*
 * VS_DEBUGCLOCKENABLE
 */
enum {
	TX_SYMBOL_CLK_REQ_FORCE = 5,
};

/*
 * VS_SAVEPOWERCONTROL
 */
enum {
	RX_SYMBOL_CLK_GATE_EN   = 0,
	SYS_CLK_GATE_EN         = 2,
	TX_CLK_GATE_EN          = 3,
	DEEP_STALL_EN           = 6,
};

/*
 * Host capability
 */
enum ufs_mtk_host_caps {
	UFS_MTK_CAP_BOOST_CRYPT_ENGINE         = 1 << 0,
	UFS_MTK_CAP_VA09_PWR_CTRL              = 1 << 1,
	UFS_MTK_CAP_DISABLE_AH8                = 1 << 2,
	UFS_MTK_CAP_BROKEN_VCC                 = 1 << 3,

	/*
	 * Override UFS_MTK_CAP_BROKEN_VCC's behavior to
	 * allow vccqx upstream to enter LPM
	 */
	UFS_MTK_CAP_ALLOW_VCCQX_LPM            = 1 << 5,
	UFS_MTK_CAP_PMC_VIA_FASTAUTO           = 1 << 6,
	UFS_MTK_CAP_TX_SKEW_FIX                = 1 << 7,
	UFS_MTK_CAP_DISABLE_MCQ                = 1 << 8,
	/* Control MTCMOS with RTFF */
	UFS_MTK_CAP_RTFF_MTCMOS                = 1 << 9,

	UFS_MTK_CAP_MCQ_BROKEN_RTC             = 1 << 10,
	UFS_MTK_CAP_MPHY_DUMP                  = 1 << 11,
	UFS_MTK_CAP_UFSHCI_PERF_HURISTIC       = 1 << 12,
};

struct ufs_mtk_crypt_cfg {
	struct regulator *reg_vcore;
	struct clk *clk_crypt_perf;
	struct clk *clk_crypt_mux;
	struct clk *clk_crypt_lp;
	int vcore_volt;
};

struct ufs_mtk_clk {
	struct ufs_clk_info *ufs_clki; /* ufshci */
	struct ufs_clk_info *ufs_sel_clki; /* Mux */
	struct ufs_clk_info *ufs_sel_max_clki; /* Max src */
	struct ufs_clk_info *ufs_sel_min_clki; /* Min src */
	struct ufs_clk_info *ufs_fde_clki; /* Mux */
	struct ufs_clk_info *ufs_fde_max_clki; /* Max src */
	struct ufs_clk_info *ufs_fde_min_clki; /* Min src */
	struct ufs_clk_info *ufs_noc_clki; /* Mux */
	struct ufs_clk_info *ufs_noc_max_clki; /* Max src */
	struct ufs_clk_info *ufs_noc_min_clki; /* Min src */
	struct regulator *reg_vcore;
	int vcore_volt;
};

struct ufs_mtk_hw_ver {
	u8 step;
	u8 minor;
	u8 major;
};

#if IS_ENABLED(CONFIG_UFS_MEDIATEK_INTERNAL)
struct tag_chipid {
	u32 size;
	u32 hw_code;
	u32 hw_subcode;
	u32 hw_ver;
	u32 sw_ver;
};
#endif

enum rpmb_key_state {
	RPMB_KEY_ST_UNKNOWN = 0x1,
	RPMB_KEY_ST_PROGRAMMED,
	RPMB_KEY_ST_NOT_PROGRAMMED,
};

struct tag_ufs {
	enum rpmb_key_state rpmb_r2_kst;  /* RPMB Region 2 Key State*/
	enum rpmb_key_state rpmb_r3_kst;  /* RPMB Region 3 Key State*/
};

struct ufs_mtk_mcq_intr_info {
	struct ufs_hba *hba;
	u32 irq;
	u8 qid;
};

struct ufs_mtk_host {
	struct phy *mphy;
	struct regulator *reg_va09;
	struct reset_control *hci_reset;
	struct reset_control *unipro_reset;
	struct reset_control *crypto_reset;
	struct reset_control *mphy_reset;
	struct ufs_hba *hba;
	struct ufs_mtk_crypt_cfg *crypt;
	struct ufs_mtk_clk mclk;
	struct ufs_mtk_hw_ver hw_ver;
	int unipro_local_ver;
	int unipro_remote_ver;
	enum ufs_mtk_host_caps caps;
	bool mphy_powered_on;
	bool unipro_lpm;
	bool ref_clk_enabled;
	bool clk_scale_up;
	bool clk_scale_forced;
	int clk_scale_mode;
	int clkscale_control_last_op;
	u32 clkscale_control_state;
	atomic_t skip_btag;
	atomic_t dbg_tp_unregister;
	atomic_t irq_affinity_boost;
	u16 ref_clk_ungating_wait_us;
	u16 ref_clk_gating_wait_us;
	u32 ip_ver;
	bool legacy_ip_ver;
	u32 host_id;
	u32 max_gear;
	u32 saved_gear;
	struct mtk_blocktag *btag;

	struct completion luns_added;
	struct delayed_work delay_eh_work;
	struct workqueue_struct *delay_eh_workq;
	struct wakeup_source *ufs_wake_lock;

	struct delayed_work phy_dmp_work;
	struct workqueue_struct *phy_dmp_workq;

	struct delayed_work ber_work;

	/* host temperature */
	int host_temp;
	const char *tz_name;
	struct thermal_zone_device *tz;
	struct delayed_work check_temp_work;
	struct workqueue_struct *check_temp_workq;

	/* re-adapt */
	struct work_struct re_adapt_work;
	struct workqueue_struct *re_adapt_workq;

	/* RPMB */
	struct semaphore rpmb_sem;
	struct scsi_device *sdev_rpmb;
	struct cdev ise_rpmb_cdev;
	struct device *rpmb_bsg_dev;
	struct request_queue	*rpmb_bsg_queue;
	spinlock_t purge_lock;
	struct timer_list purge_timer;
	bool purge_active;

	/* mbrain */
	struct ufs_mbrain_entry mb_entries[UFS_EVT_FATAL_ERR + 1][UFS_EVENT_HIST_LENGTH];
	struct workqueue_struct *mb_workq;
	ufs_mb_event_notify mb_notify;

	/* debug module */
	struct ufs_mtk_dbg *mdbg;

	bool mcq_set_intr;
	bool is_mcq_intr_enabled;
	int mcq_nr_intr;
	struct ufs_mtk_mcq_intr_info mcq_intr_info[UFSHCD_MAX_Q_NR];
	struct tag_ufs *atag;
	int cpuhp_state;
	struct hlist_node cpuhp_node;

	/* For perf heuristic integration */
	u32 ufs_mtk_qcmd_r_cmd_cnt;  // cnt is for read/write cmd handling
	u32 ufs_mtk_qcmd_w_cmd_cnt;
	struct work_struct err_handle_work; // mtk specific err handling work
	bool read_write_hw_err;  // boolean flag to capture hw error
};

#define UFSHCD_MAX_TAG	256


/*
 *  IOCTL opcode for ufs queries has the following opcode after
 *  SCSI_IOCTL_GET_PCI
 */
#define UFS_IOCTL_QUERY			0x5388

/* MTK delay of autosuspend: 500 ms */
#define MTK_RPM_AUTOSUSPEND_DELAY_MS 500

/* MTK RTT support number */
#define MTK_MAX_NUM_RTT 2

enum {
	BOOTDEV_SDMMC = 1,
	BOOTDEV_UFS   = 2
};

/* UFSHCI MTK ip version value */
enum {
	/* UFSHCI 3.1 */
	IP_VER_MT6983    = 0x10360000,
	IP_VER_MT6878    = 0x10420200,

	/* UFSHCI 4.0 */
	IP_VER_MT6897    = 0x10440000,
	IP_VER_MT6989    = 0x10450000,
	IP_VER_MT6899    = 0x10450100,
	IP_VER_MT6991_A0 = 0x10460000,
	IP_VER_MT6991_B0 = 0x10470000,
	IP_VER_MT6993    = 0x10480000,

	/* UFSHCI 5.0 */
	IP_VER_MT6995_A0 = 0x10490000,
	IP_VER_MT6995_B0 = 0x10500000,

	IP_VER_NONE      = 0xFFFFFFFF
};

enum ip_ver_legacy {
	IP_LEGACY_VER_MT6781 = 0x10380000,
	IP_LEGACY_VER_MT6879 = 0x10360000,
	IP_LEGACY_VER_MT6893 = 0x20160706
};

struct tag_bootmode {
	u32 size;
	u32 tag;
	u32 bootmode;
	u32 boottype;
};

enum {
	CLK_SCALE_FREE_RUN,
	CLK_FORCE_SCALE_DOWN,
	CLK_FORCE_SCALE_UP,
	CLK_FORCE_SCALE_G1
};

enum ufs_host {
	HOST0    = 0,
	HOST1    = 1,
	HOST_CNT = 2
};

static inline bool ufs_mtk_is_mphy_dump(struct ufs_hba *hba)
{
	struct ufs_mtk_host *host = ufshcd_get_variant(hba);

	return host->mphy && (host->caps & UFS_MTK_CAP_MPHY_DUMP);
}

#endif /* !_UFS_MEDIATEK_H */
