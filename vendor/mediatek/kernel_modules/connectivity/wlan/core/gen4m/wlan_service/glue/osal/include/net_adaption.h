/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __NET_ADAPTION_H__
#define __NET_ADAPTION_H__

#include "sys_adaption.h"

/*****************************************************************************
 *	Type definition
 *****************************************************************************/


/*****************************************************************************
 *	Macro
 *****************************************************************************/
/* Service DBDC configuration */
#define TEST_DBDC_BAND0		0
#define TEST_DBDC_BAND1		1
#define TEST_DBDC_BAND2		2	/* CFG_SUPPORT_CONNAC3X */
#define TEST_DBDC_BAND3		3

/* #ifdef DBDC_MODE  */
#if 1
#define SET_TEST_DBDC(_test_winfo, _boolean)	\
	(_test_winfo->dbdc_mode = _boolean)
#define IS_TEST_DBDC(_test_winfo)	_test_winfo->dbdc_mode
#define TEST_DBDC_BAND_NUM		4	/* CFG_SUPPORT_CONNAC3X */
#else
#define IS_TEST_DBDC(_test_winfo)	FALSE
#define TEST_DBDC_BAND_NUM		1
#endif

#define SEGPARANUM_MAX      50
#define CR_NUM_MAX			100

/* MAC behavior control */
#define SERV_TEST_MAC_TX		1
#define SERV_TEST_MAC_RX		2
#define SERV_TEST_MAC_TXRX		3
#define SERV_TEST_MAC_TXRX_RXV		4
#define SERV_TEST_MAC_RXV		5
#define SERV_TEST_MAC_RX_RXV		6

#define TEST_MAX_PATTERN_SIZE	128

#define TEST_MAX_PKT_LEN	1496
#define TEST_MIN_PKT_LEN	25

#define TEST_ANT_NUM	4
#define TEST_USER_NUM	16
#define TEST_PHY_SHIFT	0
#define TEST_ADIE_SHIFT	8

/* MAC address length */
#define SERV_MAC_ADDR_LEN	6

#define SERV_IOCTLBUFF 4096

/* Test log dump type */
#define fTEST_LOG_RXV			(1 << TEST_LOG_RXV)
#define fTEST_LOG_RDD			(1 << TEST_LOG_RDD)
#define fTEST_LOG_RE_CAL		(1 << TEST_LOG_RE_CAL)
#define fTEST_LOG_RXINFO		(1 << TEST_LOG_RXINFO)
#define fTEST_LOG_TXDUMP		(1 << TEST_LOG_TXDUMP)
#define fTEST_LOG_TEST			(1 << TEST_LOG_TEST)
#define fTEST_LOG_TXSSHOW		(1 << TEST_LOG_TXSSHOW)

/* Test ant user select */
#define TEST_ANT_USER_SEL	0x80000000

/* Test mps item length/stat */
#define TEST_MPS_ITEM_LEN	1024
#define TEST_MPS_ITEM_RUNNING	(1<<0)
#define BITS(m, n)              (~(BIT(m)-1) & ((BIT(n) - 1) | BIT(n)))

#if defined(DOT11_HE_AX)
#define MAX_MULTI_TX_STA 16
#else
#define MAX_MULTI_TX_STA 2
#endif
#define NET_UNI_TM_MAX_BAND_NUM 4
#define NET_UNI_TM_MAX_ANT_NUM 8
#define NET_UNI_TM_MAX_USER_NUM 16

#define RU_SEG_STA_CNT_MAX	4

/*****************************************************************************
 *	Enum value definition
 *****************************************************************************/

/* Test DBDC band mode for QA */
enum test_band_mode {
	TEST_BAND_MODE_UNUSE = 0,
	TEST_BAND_MODE_SINGLE = 0x01,
	TEST_BAND_MODE_DUAL = 0x02,
	TEST_BAND_MODE_SINGLE_BAND0 = 0x01000001,	/* BIT[31:24]: 0x01*/
	TEST_BAND_MODE_SINGLE_BAND1 = 0x02000001,	/* BIT[31:24]: 0x02*/
};

/* Test DBDC band type for QA */
enum test_band_type {
	TEST_BAND_TYPE_UNUSE = 0,
	TEST_BAND_TYPE_2_4G,
	TEST_BAND_TYPE_5G,
	TEST_BAND_TYPE_2_4G_5G,
	TEST_BAND_TYPE_6G,
	TEST_BAND_TYPE_2_4G_6G,
	TEST_BAND_TYPE_5G_6G,
	TEST_BAND_TYPE_2_4G_5G_6G,
};

/* Test DBDC enable for QA */
enum test_dbdc_enable {
	TEST_DBDC_DISABLE = 0,
	TEST_DBDC_ENABLE
};

/* HWTX enable for QA */
enum test_hwtx_enable {
	TEST_HWTX_DISABLE = 0,
	TEST_HWTX_ENABLE
};

/* Test bw definition */
enum test_bw_type {
	TEST_BW_20 = 0,
	TEST_BW_40,
	TEST_BW_80,
	TEST_BW_10,
	TEST_BW_5,
	TEST_BW_160C,
	TEST_BW_160NC,
	TEST_BW_0_5,
	TEST_BW_1,
	TEST_BW_6,
	TEST_BW_7,
	TEST_BW_8,
	TEST_BW_320,
	TEST_BW_NUM
};

/* Test HE GI definition */
enum test_he_gi_type {
	TEST_GI_8,
	TEST_GI_16,
	TEST_GI_32,
};

/* Test phy mode definition */
enum test_phy_mode_type {
	TEST_MODE_CCK = 0,
	TEST_MODE_OFDM,
	TEST_MODE_HTMIX,
	TEST_MODE_HTGREENFIELD,
	TEST_MODE_VHT,
	TEST_MODE_HE_24G,
	TEST_MODE_HE_5G,
	TEST_MODE_HE_SU = 8,
	TEST_MODE_HE_ER,
	TEST_MODE_HE_TB,
	TEST_MODE_HE_MU,
	TEST_MODE_VHT_MIMO,
	TEST_MODE_EHT_MU_DL_SU,
	TEST_MODE_EHT_MU_UL_SU,
	TEST_MODE_EHT_MU_DL_OFDMA = 15,
	TEST_MODE_EHT_TB_UL_OFDMA,

	/* 802.11bn */
	TEST_MODE_UHR_MU_SU = 17,
	TEST_MODE_UHR_MU_DL_OFDMA = 18,
	TEST_MODE_UHR_TB_UL_OFDMA = 19,
	TEST_MODE_UHR_ELR = 20,

	TEST_MODE_NUM
};

/* Test payload policy */
enum {
	TEST_USER_PAYLOAD = 0,
	TEST_FIXED_PAYLOAD,
	TEST_RANDOM_PAYLOAD
};

/* Test log dump type */
enum {
	TEST_LOG_RXV = 1,
	TEST_LOG_RDD,
	TEST_LOG_RE_CAL,
	TEST_LOG_TYPE_NUM,
	TEST_LOG_RXINFO,
	TEST_LOG_TXDUMP,
	TEST_LOG_TEST,
	TEST_LOG_TXSSHOW,
};

enum {
	TEST_LOG_OFF,
	TEST_LOG_ON,
	TEST_LOG_DUMP,
	TEST_LOG_CTRL_NUM,
};

enum {
	TEST_RX_STAT_BAND = 0,
	TEST_RX_STAT_PATH,
	TEST_RX_STAT_USER,
	TEST_RX_STAT_COMM,
	TEST_RX_STAT_NUM
};

/*****************************************************************************
 *	Data struct definition
 *****************************************************************************/

struct get_temp_adc {
	u_int8 u1ThermalCategory;
	u_int8 u1Reserved[3];
	u_int32 temp;
	u_int32 adc;
};

/* Test tx counters */
struct test_tx_statistic {
	u_int32 tx_cnt;
	u_int32 tx_done_cnt;	/* Tx DMA Done */
};

/* Test rx stat band info */
struct test_rx_stat_band_info {
	u_int32 mac_rx_fcs_err_cnt;
	u_int32 mac_rx_mdrdy_cnt;
	u_int32 mac_rx_len_mismatch;
	u_int32 mac_rx_fcs_ok_cnt;
	u_int32 phy_rx_fcs_err_cnt_cck;
	u_int32 phy_rx_fcs_err_cnt_ofdm;
	u_int32 phy_rx_pd_cck;
	u_int32 phy_rx_pd_ofdm;
	u_int32 phy_rx_sig_err_cck;
	u_int32 phy_rx_sfd_err_cck;
	u_int32 phy_rx_sig_err_ofdm;
	u_int32 phy_rx_tag_err_ofdm;
	u_int32 phy_rx_mdrdy_cnt_cck;
	u_int32 phy_rx_mdrdy_cnt_ofdm;
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	u_int32 aci_hit_low;
	u_int32 aci_hit_high;
	u_int32 phy_rx_pd_alr; /* band info v2*/
	u_int32 mac_rx_u2m_mpdu_cnt; /* band info v2*/
#endif
};

/* Test rx stat path info */
struct test_rx_stat_path_info {
	u_int32 rcpi;
	u_int32 rssi;
	u_int32 fagc_ib_rssi;
	u_int32 fagc_wb_rssi;
	u_int32 inst_ib_rssi;
	u_int32 inst_wb_rssi;
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	u_int32 adc_rssi;
	u_int32 cca_idle_pwr;
#endif
};

/* Test rx stat user info */
struct test_rx_stat_user_info {
	s_int32 freq_offset_from_rx;
	u_int32 snr;
	u_int32 fcs_error_cnt;
};

/* Test rx stat comm info */
struct test_rx_stat_comm_info {
	u_int32 rx_fifo_full;
#if (CFG_SUPPORT_CONNAC3X == 0) && (CFG_SUPPORT_CONNAC5X == 0)
	u_int32 aci_hit_low;
	u_int32 aci_hit_high;
#endif
	u_int32 mu_pkt_count;
	u_int32 sig_mcs;
	u_int32 sinr;
	u_int32 driver_rx_count;
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	u_int32 ne_var_db;
#endif
};

/* Test rx stat */
struct test_rx_stat {
	struct test_rx_stat_band_info rx_st_band[TEST_DBDC_BAND_NUM];
	struct test_rx_stat_path_info rx_st_path[TEST_ANT_NUM];
	struct test_rx_stat_user_info rx_st_user[TEST_USER_NUM];
	struct test_rx_stat_comm_info rx_st_comm;
};

/* Test rx stat union */
struct test_rx_stat_u {
	union {
		struct test_rx_stat_band_info rx_st_band;
		struct test_rx_stat_path_info rx_st_path;
		struct test_rx_stat_user_info rx_st_user;
		struct test_rx_stat_comm_info rx_st_comm;
	} u;
};

struct test_rx_stat_leg {
	u_int32 mac_rx_fcs_err_cnt;
	u_int32 mac_rx_mdrdy_cnt;
	u_int32 phy_rx_fcs_err_cnt_cck;
	u_int32 phy_rx_fcs_err_cnt_ofdm;
	u_int32 phy_rx_pd_cck;
	u_int32 phy_rx_pd_ofdm;
	u_int32 phy_rx_sig_err_cck;
	u_int32 phy_rx_sfd_err_cck;
	u_int32 phy_rx_sig_err_ofdm;
	u_int32 phy_rx_tag_err_ofdm;
	u_int32 wb_rssi0;
	u_int32 ib_rssi0;
	u_int32 wb_rssi1;
	u_int32 ib_rssi1;
	u_int32 phy_rx_mdrdy_cnt_cck;
	u_int32 phy_rx_mdrdy_cnt_ofdm;
	u_int32 driver_rx_cnt;
	u_int32 rcpi0;
	u_int32 rcpi1;
	s_int32 freq_offset_rx;
	u_int32 rssi0;
	u_int32 rssi1;
	u_int32 rx_fifo_full;
	u_int32 mac_rx_len_mismatch;
	u_int32 mac_rx_fcs_err_cnt_band1;
	u_int32 mac_rx_mdrdy_cnt_band1;
	u_int32 fagc_ib_rssi[TEST_ANT_NUM];
	u_int32 fagc_wb_rssi[TEST_ANT_NUM];
	u_int32 inst_ib_rssi[TEST_ANT_NUM];
	u_int32 inst_wb_rssi[TEST_ANT_NUM];
	u_int32 aci_hit_low;
	u_int32 aci_git_high;
	u_int32 driver_rx_cnt1;
	u_int32 rcpi2;
	u_int32 rcpi3;
	u_int32 rssi2;
	u_int32 rssi3;
	u_int32 snr0;
	u_int32 snr1;
	u_int32 snr2;
	u_int32 snr3;
	u_int32 rx_fifo_full_band1;
	u_int32 mac_rx_len_mismatch_band1;
	u_int32 phy_rx_pd_cck_band1;
	u_int32 phy_rx_pd_ofdm_band1;
	u_int32 phy_rx_sig_err_cck_band1;
	u_int32 phy_rx_sfd_err_cck_band1;
	u_int32 phy_rx_sig_err_ofdm_band1;
	u_int32 phy_rx_tag_err_ofdm_band1;
	u_int32 phy_rx_mdrdy_cnt_cck_band1;
	u_int32 phy_rx_mdrdy_cnt_ofdm_band1;
	u_int32 phy_rx_fcs_err_cnt_cck_band1;
	u_int32 phy_rx_fcs_err_cnt_ofdm_band1;
	u_int32 mu_pkt_cnt;
	u_int32 sig_mcs;
	u_int32 sinr;
	u_int32 rxv_rssi;
	u_int32 mac_rx_fcs_ok_cnt;
	u_int32 leg_rssi_sub[8];
	s_int32 user_rx_freq_offset[TEST_USER_NUM];
	u_int32 user_snr[TEST_USER_NUM];
	u_int32 fcs_error_cnt[TEST_USER_NUM];
};

#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)

struct hqa_rx_band_info
{
	/* mac part */
	u_int32 u4MacRxFcsErrCnt;
	u_int32 u4MacRxLenMisMatch;
	u_int32 u4MacRxFcsOkCnt;
	u_int32 u4Reserved1[2];
	u_int32 u4MacRxMdrdyCnt;

	/* phy part */
	u_int32 u4PhyRxFcsErrCntCck;
	u_int32 u4PhyRxFcsErrCntOfdm;
	u_int32 u4PhyRxPdCck;
	u_int32 u4PhyRxPdOfdm;
	u_int32 u4PhyRxSigErrCck;
	u_int32 u4PhyRxSfdErrCck;
	u_int32 u4PhyRxSigErrOfdm;
	u_int32 u4PhyRxTagErrOfdm;
	u_int32 u4PhyRxMdrdyCntCck;
	u_int32 u4PhyRxMdrdyCntOfdm;
};

struct hqa_rx_user_info
{
	u_int32 u4FreqOffsetFromRx;
	u_int32 u4Snr;
	u_int32 u4FcsErrorCnt;
};

struct hqa_rx_comm_info
{
	u_int32 u4MacRxFifoFull;
	u_int32 u4Reserved1[2];

	u_int32 u4AciHitLow;
	u_int32 u4AciHitHigh;
};

struct hqa_rx_rxv_info
{
	u_int32 u4Rcpi;
	u_int32 u4Rssi;
	u_int32 u4Snr;
	u_int32 u4AdcRssi;
};

struct hqa_rx_rssi_info
{
	u_int32 u4RssiIb;
	u_int32 u4RssiWb;
	u_int32 u4CcaIdlePwr;
	u_int32 u4Reserved1;
};

struct hqa_rx_band_info_ext1
{
	/* mac part */
	u_int32 u4RxU2MMpduCnt;

	/* phy part */
	u_int32 u4PhyRxPdAlr;
	u_int32 u4Reserved[3];
};

struct hqa_rx_comm_info_ext1
{
	u_int32 u4DrvRxCnt;
	u_int32 u4Sinr;
	u_int32 u4MuRxCnt;
	/* mac part */
	u_int32 u4Reserved0[4];

	/* phy part */
	u_int32 u4EhtSigMcs;
	u_int32 u4Reserved1[3];
};

struct hqa_rx_user_info_ext1
{
	u_int32 u4NeVarDbAllUser;
	u_int32 u4Reserved1[3];
};

struct hqa_m_rx_stat {
	struct hqa_rx_band_info rInfoBand[NET_UNI_TM_MAX_BAND_NUM];
	struct hqa_rx_band_info_ext1 rInfoBandExt1[NET_UNI_TM_MAX_BAND_NUM];
	struct hqa_rx_comm_info rInfoComm[NET_UNI_TM_MAX_BAND_NUM];
	struct hqa_rx_comm_info_ext1 rInfoCommExt1[NET_UNI_TM_MAX_BAND_NUM];

	/* rxv part */
	struct hqa_rx_rxv_info rInfoRXV[NET_UNI_TM_MAX_ANT_NUM];

	/* RSSI */
	struct hqa_rx_rssi_info rInfoFagc[NET_UNI_TM_MAX_ANT_NUM];
	struct hqa_rx_rssi_info rInfoInst[NET_UNI_TM_MAX_ANT_NUM];

	/* User */
	struct hqa_rx_user_info rInfoUser[NET_UNI_TM_MAX_USER_NUM];
	struct hqa_rx_user_info_ext1 rInfoUserExt1[NET_UNI_TM_MAX_USER_NUM];
};
#else
/* For mobile temp use */
struct hqa_m_rx_stat {
	u_int32 mac_rx_fcs_err_cnt;
	u_int32 mac_rx_mdrdy_cnt;
	u_int32 phy_rx_fcs_err_cnt_cck;
	u_int32 phy_rx_fcs_err_cnt_ofdm;
	u_int32 phy_rx_pd_cck;
	u_int32 phy_rx_pd_ofdm;
	u_int32 phy_rx_sig_err_cck;
	u_int32 phy_rx_sfd_err_cck;
	u_int32 phy_rx_sig_err_ofdm;
	u_int32 phy_rx_tag_err_ofdm;
	u_int32 wb_rssi0;
	u_int32 ib_rssi0;
	u_int32 wb_rssi1;
	u_int32 ib_rssi1;
	u_int32 phy_rx_mdrdy_cnt_cck;
	u_int32 phy_rx_mdrdy_cnt_ofdm;
	u_int32 driver_rx_count;
	u_int32 rcpi0;
	u_int32 rcpi1;
	s_int32 freq_offset_from_rx;
	u_int32 rssi0;
	u_int32 rssi1;
	u_int32 rx_fifo_full;  /* out_of_resource */
	u_int32 mac_rx_len_mismatch;
	u_int32 mac_rx_fcs_err_cnt_band1;
	u_int32 mac_rx_mdrdy_cnt_band1;
	u_int32 fagc_ib_RSSSI0;
	u_int32 fagc_ib_RSSSI1;
	u_int32 fagc_ib_RSSSI2;
	u_int32 fagc_ib_RSSSI3;
	u_int32 fagc_wb_RSSSI0;
	u_int32 fagc_wb_RSSSI1;
	u_int32 fagc_wb_RSSSI2;
	u_int32 fagc_wb_RSSSI3;
	u_int32 inst_ib_RSSSI0;
	u_int32 inst_ib_RSSSI1;
	u_int32 inst_ib_RSSSI2;
	u_int32 inst_ib_RSSSI3;
	u_int32 inst_wb_RSSSI0;
	u_int32 inst_wb_RSSSI1;
	u_int32 inst_wb_RSSSI2;
	u_int32 inst_wb_RSSSI3;
	u_int32 aci_hit_low;
	u_int32 aci_hit_high;
	u_int32 driver_rx_count1;
	u_int32 rcpi2;
	u_int32 rcpi3;
	u_int32 rssi2;
	u_int32 rssi3;
	u_int32 snr0;
	u_int32 snr1;
	u_int32 snr2;
	u_int32 snr3;
	u_int32 rx_fifo_full_band1;
	u_int32 mac_rx_len_mismatch_band1;
	u_int32 phy_rx_pd_cck_band1;
	u_int32 phy_rx_pd_ofdm_band1;
	u_int32 phy_rx_sig_err_cck_band1;
	u_int32 phy_rx_sfd_err_cck_band1;
	u_int32 phy_rx_sig_err_ofdm_band1;
	u_int32 phy_rx_tag_err_ofdm_band1;
	u_int32 phy_rx_mdrdy_cnt_cck_band1;
	u_int32 phy_rx_mdrdy_cnt_ofdm_band1;
	u_int32 phy_rx_fcs_err_cnt_cck_band1;
	u_int32 phy_rx_fcs_err_cnt_ofdm_band1;
	u_int32 mu_pkt_count;
	u_int32 sig_mcs;
	u_int32 sinr;
	u_int32 rxv_rssi;
	/* u_int32 reserved[184]; */
	u_int32 phy_mdrdy;
	u_int32 noise_floor;
	u_int32 all_len_mismatch_ch_cnt_band0;
	u_int32 all_len_mismatch_ch_cnt_band1;
	u_int32 all_mac_mdrdy0;
	u_int32 all_mac_mdrdy1;
	u_int32 all_fcs_err0;
	u_int32 all_fcs_err1;
	u_int32 rx_ok0;
	u_int32 rx_ok1;
	u_int32 per0;
	u_int32 per1;
};

#endif

struct hqa_comm_rx_stat {
	union {
		struct hqa_m_rx_stat r_test_m_hqa_rx_stat;
	} u;
};

/*****************************************************************************
 * Test capability
 * VER 0x0001: Init version
 * VER 0x0002: Add hw_tx support, channel_band_dbdc
 * VER 0x0003: CFG_SUPPORT_CONNAC3X: Add little core support,
 *             channel_band_dbdc_ext
 * VER 0x0004: Add DBDC/MIMO switch support or not
 * VER 0x0005: Add eMLSR, PHY num, Adie num
 * VER 0x0006: Add WiFi path by band, bandwidth by band, MRL+/ALR,
 *             Bandwidth duplicated debug
 *****************************************************************************/

#define GET_CAPABILITY_VER	0x0008
#define GET_CAPABILITY_TAG_NUM	2

/* phy capability */
#define GET_CAPABILITY_TAG_PHY	1
#define GET_CAPABILITY_TAG_PHY_LEN	16

/* phy capability ext */
#define GET_CAPABILITY_TAG_PHY_EXT	2
#define GET_CAPABILITY_TAG_PHY_EXT_LEN	16

/* phy capability rx info */
#define GET_CAPABILITY_TAG_RX_INFO	3
#define GET_CAPABILITY_TAG_RX_INFO_LEN	64

struct test_capability_ph_cap {
	/* header */
	u_int32 tag;		/* GET_CAPABILITY_TAG_PHY */
	u_int32 tag_len;	/* GET_CAPABILITY_TAG_PHY_LEN */

	/* content: GET_CAPABILITY_TAG_PHY_LEN */

	/* BIT0: 11 a/b/g, BIT1: 11n, BIT2: 11ac, BIT3: 11ax */
	u_int32 protocol;

	/* 1:1x1, 2:2x2, ... */
	u_int32 max_ant_num;

	/* BIT0: DBDC support */
	u_int32 dbdc;

	/* BIT0: TxLDPC, BTI1: RxLDPC, BIT2: TxSTBC, BIT3: RxSTBC */
	u_int32 coding;

	/* BIT0: 2.4G, BIT1: 5G, BIT2: 6G */
	u_int32 channel_band;

	/* BIT0: BW20, BIT1: BW40, BIT2: BW80 */
	/* BIT3: BW160C, BIT4: BW80+80(BW160NC) */
	/* BIT5: BW320 */
	u_int32 max_bandwidth;

	/* BIT0: Band0 2.4G, BIT1: Band0 5G, BIT2: Band0 6G */
	/* BIT16: Band1 2.4G, BIT17: Band1 5G, BIT18: Band1 6G */
	u_int32 channel_band_dbdc;

	/* BIT0: Band2 2.4G, BIT1: Band2 5G, BIT2: Band2 6G */
	/* BIT16: Band3 2.4G, BIT17: Band3 5G, BIT18: Band3 6G */
	u_int32 channel_band_dbdc_ext;	/* CFG_SUPPORT_CONNAC3X */

	/* BIT[7:0]: PHY index (bitwise) */
	/* BIT[15:8]: Adie index (bitwise) */
	u_int32 phy_adie_index; /* phy_adie_index CFG_SUPPORT_CONNAC3X */

	/* BIT[7:0]: Band0 TX path num */
	/* BIT[15:8]: Band0 RX path num */
	/* BIT[23:16]: Band1 TX path num */
	/* BIT[31:24]: Band1 RX path num */
	u_int32 band_0_1_wf_path_num;

	/* BIT[7:0]: Band2 TX path num */
	/* BIT[15:8]: Band2 RX path num */
	/* BIT[23:16]: Band3 TX path num */
	/* BIT[31:24]: Band3 RX path num */
	u_int32 band_2_3_wf_path_num;

	/* BIT[7:0]: Band0 system bandwidth */
	/* BIT[15:8]: Band1 system bandwidth */
	/* BIT[23:16]: Band2 system bandwidth */
	/* BIT[31:24]: Band3 system bandwidth */
	u_int32 band_bandwidth;

	u_int32 reserved[4];
};

struct test_capability_ext_cap {
	/* header */
	u_int32 tag;		/* GET_CAPABILITY_TAG_PHY_EXT */
	u_int32 tag_len;	/* GET_CAPABILITY_TAG_PHY_EXT_LEN */

	/* content: GET_CAPABILITY_TAG_PHY_EXT_LEN */

	/* BIT0: AntSwap */
	/* BIT1: HW TX support */
	/* BIT2: Little core support */
	/* BIT3: XTAL trim support */
	/* BIT4: DBDC/MIMO switch support */
	/* BIT5: eMLSR support */
	/* BIT6: MLR+, ALR support */
	/* BIT7: Bandwidth duplicated debug support */
	/* BIT8: dRU support */

	u_int32 feature1;
	u_int32 reserved[15];
};

struct test_capability_rx_info_cap {
	/* header */
	u_int32 tag;		/* GET_CAPABILITY_TAG_RX_INFO */
	u_int32 tag_len;	/* GET_CAPABILITY_TAG_RX_INFO_LEN */

	/* content: GET_CAPABILITY_TAG_RX_INFO_LEN */

	/* reserved 64 */
	u_int32 rx_info[64];
};

struct test_capability {
	u_int32 version;
	u_int32 tag_num;
	struct test_capability_ph_cap ph_cap;
	struct test_capability_ext_cap ext_cap;
	struct test_capability_rx_info_cap rx_info_cap;
};

/* Test mps for service */
struct test_mps_setting {
	u_int32 tx_mode;
	u_int32 mcs;
	u_int32 pkt_len;
	u_int32 pkt_cnt;
	u_int32 pwr;
	u_int32 nss;
	u_int32 pkt_bw;
	u_int16 tx_ant;
	/* padding 2 bytes */
	u_int8	padding[2];
};

struct test_mps_cb {
	u_int32 mps_cnt;
	struct test_mps_setting *mps_setting;
};

/* Test tx power feature parameters */
struct test_txpwr_param {
	u_int32 ant_idx;
	u_int32 power;
	u_int32 channel;
	u_int32 band_idx;
	u_int32 ch_band;
	u_int32 powertype;
	u_int32 country;
	u_int32 feature_option;
};

/* Test band state for UI/driver communication */
struct test_band_state {
	/* The single/dual band which UI wants to show */
	u_int32 band_mode;
	/* The a/g band type which driver shall configure */
	u_int32 band_type;
};

struct test_ru_info {
	u_int32 aid;
	u_int32 allocation;
	u_int32 ru_index;
	u_int32 rate;
	u_int32 ldpc;
	u_int32 nss;
	u_int32 start_sp_st;
	u_int32 mpdu_length;
	s_int32 alpha;
	u_int32 ru_mu_nss;
	/* end of user input*/
	u_int32 t_pe;
	u_int32 afactor_init;
	u_int32 symbol_init;
	u_int32 excess;
	u_int32 dbps;
	u_int32 cbps;
	u_int32 dbps_s;
	u_int32 cbps_s;
	u_int32 pld;
	u_int32 avbits;
	u_int32 dbps_last;
	u_int32 cbps_last;
	u_int32 tx_time_x5;
	u_int8 ldpc_extr_sym;
	u_int8 pe_disamb;
	s_int16 punc;
	u_int32 l_len;
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	u_int8 ps160;
	u_int8 isEHT;
	boolean dRU_valid;
	boolean dRU_en;
#endif
	boolean valid;
	/* padding 3 bytes */
	u_int8	padding[3];
};

struct test_ch_sw_mode {
	u_int32 ch_sw_mode;
	u_int32 ch_band;
	u_int32 sub_channel_sel;
	u_int32 sub_primary_sel;
};

/* Test configuration for service */
struct test_configuration {
	/* Test operated mode */
	u_int32 op_mode;

	/* Tx frame */
	u_int8 addr1[SERV_MAC_ADDR_LEN];
	u_int8 addr2[SERV_MAC_ADDR_LEN];
	u_int8 addr3[SERV_MAC_ADDR_LEN];
	u_int16 seq;
	u_int8 payload[TEST_MAX_PATTERN_SIZE];
	u_int32 fc;
	u_int32 dur;
	u_int32 tx_len;
	u_int32 fixed_payload;	/* Normal:0,Repeat:1,Random:2 */

	/* Tx */
	struct test_ru_info ru_info_list[RU_SEG_STA_CNT_MAX];
	struct test_ch_sw_mode chsw_mode;
	u_int32 aifs;
	u_int32 pkt_tx_time;

	/* Rx */
	u_int32 rx_filter_pkt_len;
	u_int32 mu_rx_aid;
	u_int8 own_mac[SERV_MAC_ADDR_LEN];
	u_int8 rx_filter_en;
	boolean pkt_tx_time_en;

	/* Test Tx statistic */
	struct test_tx_statistic tx_stat;

	/* Phy */
	u_int8 channel;
	u_int8 ch_band;
	u_int16 puncture;	/* 11be */
	u_int32 wlan_id_offset;

	u_int16 tx_ant;
	u_int16 rx_ant;

	u_int8 pri_sel;
	u_int8 tx_mode;
	u_int8 bw;
	u_int8 per_pkt_bw;

	u_int8 mcs;
	u_int8 nss;
	u_int8 stbc;
	u_int8 ldpc;	/* 0:BCC 1:LDPC */

	u_int8 sgi;
	u_int8 fagc_path;
	u_int8 channel_2nd;
	u_int8 max_pkt_ext;

	u_int32 rf_freq_offset;
	u_int32 thermal_val;

	/* Tx power */
	struct test_txpwr_param pwr_param;
	s_int8 tx_pwr[TEST_ANT_NUM];

	/* Tx Tone */
	u_int32 tx_tone_en;
	u_int32 ant_idx;
	u_int32 tone_type;
	u_int32 tone_freq;
	u_int32 dc_offset_I;
	u_int32 dc_offset_Q;
	u_int32 rf_pwr;
	u_int32 digi_pwr;

	/* Continuous Tx */
	u_int32 ant_mask;
	u_int32 rate;
	u_int32 tx_fd_mode;

	/* MPS related */
	struct test_mps_cb mps_cb;

	u_int32 seg_sta_cnt[RU_SEG_STA_CNT_MAX];

	/*iBF, eBF*/
	u_int8 ibf;
	u_int8 ebf;

	u_int8 ueq;	/* 11bn */

	/* sx type */
	boolean sx_type_enable;
	u_int8 sx_type;

	/* padding 3 byte */
	u_int8 padding[3];
};

/* Test wlan information for service */
struct test_wlan_info {
	struct net_device *net_dev;
	u_int32 chip_id;

	/* DBDC */
	boolean dbdc_mode;

	/* fw info */
	u_int8 ram_built_date[15];	/* Build date string */

	/* Chip cap */
	boolean support_6g;

	/* EEPROM related information */
	boolean use_efuse;
	u_int8 e2p_cur_mode;
	u_int8 e2p_access_mode;

	/* wlan oid handler */
	wlan_oid_handler_t oid_funcptr;

	/*connsys emi phy memory start addr*/
	phys_addr_t emi_phy_base;

	/*connsys emi total phy memory size*/
	unsigned long long emi_phy_size;

	/* HW Tx on off */
	u_int32 hw_tx_enable;

	/* icap parameter */
	u_int32 icap_emi_start_addr;
	u_int32 icap_emi_end_addr;
	u_int32 icap_emi_msb_addr;
	u_int8 icap_arch;
	u_int8 icap_bitwidth;
	u_int8 icap_phy_idx;

	/* padding 1 byte */
	u_int8 padding;
};

#define READ_CR_NUM_MAX 100
/* Test control register read/write for service */
struct test_register {
	u_int32 cr_addr;
	/* Determine size by cr_num */
	u_int32 *cr_val;
	/* For rf reg read/write only */
	u_int32 wf_sel;
		/* For read/write bulk cr usage */
	u_int16 cr_num;
	/* padding 2 bytes */
	u_int8	padding[2];
};

/* Test eeprom read/write for service */
struct test_eeprom {
	u_int16 offset;
	/* For read/write bulk cr usage */
	u_int16 length;
	/* Determine size by length */
	u_int8 value[25600];  /* stored 2 bytes swap done content */
	/* For get efuse block count only */
	u_int32 efuse_free_block;
	u_int32 efuse_total_block;
	/* For efuse die idx */
	u_int16 efuse_die_idx;
	/* padding 2 bytes */
	u_int8	padding[2];
};

struct list_mode_tx_seg_header {
	u_int32	u4ExtId;
	u_int32	u4FC;
	u_int32	u4Dur;
	u_int32	u4SeqID;
	u_int32	u4TxLen;
	u_int8	aucSourceAddr[SERV_MAC_ADDR_LEN];
	u_int8	aucDestAddr[SERV_MAC_ADDR_LEN];
	u_int8	aucBSSID[SERV_MAC_ADDR_LEN];
	u_int32	u4STBC;
	u_int32	u4SegNum;
	u_int32	u4SegParaNum;

	u_int32	au4Buffer[];
};

struct list_mode_rx_seg_header {
	u_int32	u4ExtId;
	u_int8	aucOwnMac[SERV_MAC_ADDR_LEN];
	u_int32	u4SegNum;
	u_int32	u4SegParaNum;

	u_int32	au4Buffer[];
};

struct list_mode_rx_get_status {
	u_int32	u4ExtId;
	u_int32	u4SegNumStart;
};

struct list_mode_rx_status {
	u_int32	u4RXOK;
	u_int32	u4FCSErr;
	u_int32	u4RSSI0;
	u_int32	u4RSSI1;
};

struct list_mode_gen_seg {
	u_int32	u4ExtId;
	u_int32	u4TestType;
};

struct list_mode_seg_cfg {
	u_int32	u4OfsTime;
	u_int32	u4MeasTime;
	u_int32	u4PrepareTime;
};

#define	LIST_SEG_MAX 100
#define LIST_MODE_FW_SEG_NUM_MAX	6
#define LIST_MODE_FW_SEG_PARA_NUM_MAX 30

struct list_mode_event {
	u_int16	u2Status;
	u_int32	u4ExtId;
	u_int32	u4SegNumTotal;
	u_int32	u4SegNumRead;
	union {
		u_int32 u4TxStatus[LIST_SEG_MAX];
		struct list_mode_rx_status tRxStatus[LIST_SEG_MAX];
		struct list_mode_seg_cfg tSegCfg[LIST_SEG_MAX];
	};
};

/* Test tmr for service */
struct test_tmr_info {
	u_int32 setting;
	u_int32 version;
	u_int32 through_hold;
	u_int32 iter;
	u_int32 toae_cal;
	u_int32 band_idx;
};

/* Test operation hook handlers for service */
struct test_operation {
	s_int32 (*op_set_tx_path)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_set_rx_path)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_log_on_off)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		u_int32 log_type,
		u_int32 log_ctrl,
		u_int32 log_size);
	s_int32 (*op_dbdc_tx_tone)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_dbdc_continuous_tx)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_get_tx_info)(
		struct test_wlan_info *winfos,
		struct test_configuration *test_configs_band0,
		struct test_configuration *test_configs_band1,
		struct test_configuration *test_configs_band2);
	s_int32 (*op_set_rx_filter_pkt_len)(
		struct test_wlan_info *winfos,
		u_int8 enable, u_char band_idx, u_int32 rx_pkt_len);
	s_int32 (*op_get_antswap_capability)(
			struct test_wlan_info *winfos,
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
			u_char band_idx,
#endif /* (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1) */
			u_int32 *antswap_support);
	s_int32 (*op_set_antswap)(
			struct test_wlan_info *winfos,
			u_int32 ant);
	s_int32 (*op_set_freq_offset)(
		struct test_wlan_info *winfos,
		u_int32 freq_offset, u_char band_idx);
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	s_int32 (*op_set_freq_offset_C2)(
		struct test_wlan_info *winfos,
		u_int32 freq_offset, u_char band_idx);
#endif
	s_int32 (*op_set_test_mode_start)(
		struct test_wlan_info *winfos);
	s_int32 (*op_set_test_mode_abort)(
		struct test_wlan_info *winfos);
	s_int32 (*op_start_tx)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_stop_tx)(
		struct test_wlan_info *winfos,
		u_char band_idx);
	s_int32 (*op_start_rx)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_stop_rx)(
		struct test_wlan_info *winfos,
		u_char band_idx);
	s_int32 (*op_set_channel)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_set_tx_content)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
	s_int32 (*op_set_tmr)(
		struct test_wlan_info *winfos,
		struct test_tmr_info *test_tmr);
	s_int32 (*op_set_preamble)(
		struct test_wlan_info *winfos,
		u_char mode);
	s_int32 (*op_set_rate)(
		struct test_wlan_info *winfos,
		u_char mcs);
	s_int32 (*op_set_system_bw)(
		struct test_wlan_info *winfos,
		u_char sys_bw);
	s_int32 (*op_set_per_pkt_bw)(
		struct test_wlan_info *winfos,
		u_char per_pkt_bw);
	s_int32 (*op_reset_txrx_counter)(
		struct test_wlan_info *winfos);
	s_int32 (*op_set_rx_vector_idx)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		u_int32 group1,
		u_int32 group2);
	s_int32 (*op_set_fagc_rssi_path)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		u_int32 fagc_path);
	s_int32 (*op_get_capability)(
		struct test_wlan_info *winfos,
		struct test_capability *capability);
	s_int32 (*op_calibration_test_mode)(
		struct test_wlan_info *winfos,
		u_char mode);
	s_int32 (*op_set_icap_start)(
		struct test_wlan_info *winfos,
		u_int8 *data);
	s_int32 (*op_get_icap_status)(
		struct test_wlan_info *winfos,
		s_int32 *icap_stat);
	s_int32 (*op_get_icap_max_data_len)(
		struct test_wlan_info *winfos,
		u_long *max_data_len);
	s_int32 (*op_get_icap_data)(
		struct test_wlan_info *winfos,
		s_int32 *icap_cnt,
		s_int32 *icap_data,
		u_int32 wf_num,
		u_int32 iq_type);
	s_int32 (*op_do_cal_item)(
		struct test_wlan_info *winfos,
		u_int32 item, u_char band_idx);
	s_int32 (*op_set_band_mode)(
		struct test_wlan_info *winfos,
		struct test_band_state *band_state);
	s_int32 (*op_mps_start)(
		struct test_wlan_info *winfos,
		u_char band_idx);
	s_int32 (*op_mps_set_nss)(
		struct test_wlan_info *winfos,
		u_int32 len,
		struct test_mps_setting *mps_setting);
	s_int32 (*op_mps_set_per_packet_bw)(
		struct test_wlan_info *winfos,
		u_int32 len,
		struct test_mps_setting *mps_setting);
	s_int32 (*op_mps_set_packet_count)(
		struct test_wlan_info *winfos,
		u_int32 len,
		struct test_mps_setting *mps_setting);
	s_int32 (*op_mps_set_payload_length)(
		struct test_wlan_info *winfos,
		u_int32 len,
		struct test_mps_setting *mps_setting);
	s_int32 (*op_mps_set_power_gain)(
		struct test_wlan_info *winfos,
		u_int32 len,
		struct test_mps_setting *mps_setting);
	s_int32 (*op_mps_set_seq_data)(
		struct test_wlan_info *winfos,
		u_int32 len,
		struct test_mps_setting *mps_setting);
	/* For test phy usage */
	s_int32 (*op_get_tx_pwr)(
		struct test_wlan_info *winfos,
		struct test_configuration *configs,
		u_char band_idx,
		u_char channel,
		u_char ant_idx,
		u_int32 *power);
	s_int32 (*op_get_tx_default_pwr)(
		struct test_wlan_info *winfos,
		struct test_configuration *configs,
		u_char band_idx,
		u_char channel,
		u_char ant_idx,
		u_int32 country,
		u_int32 feature_option,
		u_int32 *power);
	s_int32 (*op_set_get_pwr_type)(
		struct test_wlan_info *winfos,
		u_int32_t powertype);
	s_int32 (*op_set_tx_pwr)(
		struct test_wlan_info *winfos,
		struct test_configuration *configs,
		u_char band_idx,
		struct test_txpwr_param *pwr_param);
	s_int32 (*op_write_mac_bbp_reg)(
		struct test_wlan_info *winfos,
		struct test_register *regs);
	s_int32 (*op_read_bulk_mac_bbp_reg)(
		struct test_wlan_info *winfos,
		struct test_register *regs);
	s_int32 (*op_read_bulk_rf_reg)(
		struct test_wlan_info *winfos,
		struct test_register *regs);
	s_int32 (*op_write_bulk_rf_reg)(
		struct test_wlan_info *winfos,
		struct test_register *regs);
	s_int32 (*op_read_bulk_eeprom)(
		struct test_wlan_info *winfos,
		struct test_eeprom *eprms);
	s_int32 (*op_write_bulk_eeprom)(
		struct test_wlan_info *winfos,
		struct test_eeprom *eprms);
	s_int32 (*op_get_free_efuse_block)(
		struct test_wlan_info *winfos,
		struct test_eeprom *eprms);
	s_int32 (*op_get_freq_offset)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		u_int32 *freq_offset);
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	s_int32 (*op_get_freq_offset_C2)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		u_int32 *freq_offset);
#endif
	s_int32 (*op_get_cfg_on_off)(
		struct test_wlan_info *winfos,
		u_int32 type,
		u_int32 band_idx,
		u_int32 ch_band,
		u_int32 *result);
	s_int32 (*op_get_recal_cnt)(
		struct test_wlan_info *winfos,
		u_int32 *recal_cnt,
		u_int32 *recal_dw_num);
	s_int32 (*op_get_recal_content)(
		struct test_wlan_info *winfos,
		u_int32 *content);
	s_int32 (*op_get_rdd_content)(
		struct test_wlan_info *winfos,
		u_int32 *content,
		u_int32 *total_cnt);
	s_int32 (*op_get_rdd_cnt)(
		struct test_wlan_info *winfos,
		u_int32 *rdd_cnt,
		u_int32 *rdd_dw_num);
	s_int32 (*op_get_rxv_cnt)(
		struct test_wlan_info *winfos,
		u_int32 *rxv_cnt,
		u_int32 *rxv_dw_num);
	s_int32 (*op_get_rxv_content)(
		struct test_wlan_info *winfos,
		u_int32 dw_cnt,
		u_int32 *content);
	s_int32 (*op_get_thermal_val)(
		struct test_wlan_info *winfos,
		struct test_configuration *configs,
		u_char band_idx,
		u_int32 *value);
	s_int32 (*op_set_cfg_on_off)(
		struct test_wlan_info *winfos,
		u_int32 type,
		u_int32 enable,
		u_int32 band_idx,
		u_int32 ch_band);
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	s_int32 (*op_set_max_pac_ext)(
		struct test_wlan_info *winfos,
		u_int32 mac_pac_ext);
#endif
	s_int32 (*op_set_rdd_test)(
		struct test_wlan_info *winfos,
		u_int32 rdd_idx,
		u_int32 rdd_sel,
		u_int32 enable);
	s_int32 (*op_get_rx_stat)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_rx_stat *rx_stat);
	s_int32 (*op_get_wf_path_comb)(
		struct test_wlan_info *winfos,
		u_int8 band_idx,
		boolean dbdc_mode_en,
		u_int8 *path,
		u_int8 *path_len);
	s_int32 (*op_get_rx_stat_band)(
		struct test_wlan_info *winfos,
		u_int8 band_idx,
		u_int8 blk_idx,
		struct test_rx_stat_band_info *rx_st_band,
		u_int32 precise_rssi);
	s_int32 (*op_get_rx_stat_path)(
		struct test_wlan_info *winfos,
		u_int8 band_idx,
		u_int8 blk_idx,
		struct test_rx_stat_path_info *rx_st_path);
	s_int32 (*op_get_rx_stat_user)(
		struct test_wlan_info *winfos,
		u_int8 band_idx,
		u_int8 blk_idx,
		struct test_rx_stat_user_info *rx_st_user);
	s_int32 (*op_get_rx_stat_comm)(
		struct test_wlan_info *winfos,
		u_int8 band_idx,
		u_int8 blk_idx,
		struct test_rx_stat_comm_info *rx_st_comm);
	s_int32 (*op_listmode_cmd)(
		struct test_wlan_info *winfos,
		u_int8 *para,
		u_int16 para_len,
		u_int32 *rsp_len,
		void *rsp_data);
	s_int32 (*op_set_efem_mode)(
		struct test_wlan_info *winfos,
		u_int32 band_idx,
		u_int32 ch_band,
		u_int32 wf_path,
		u_int32 enable,
		u_int32 mode,
		u_int32 level);
	s_int32 (*op_set_tx_gain)(
		struct test_wlan_info *winfos,
		u_int32 band_idx,
		u_int32 ch_band,
		u_int32 wf_path,
		u_int32 enable,
		u_int32 gain_type,
		u_int32 value);
	s_int32 (*op_set_etssi_gain)(
		struct test_wlan_info *winfos,
		u_int32 band_idx,
		u_int32 ch_band,
		u_int32 wf_path,
		u_int32 enable,
		u_int32 gain_value);
	s_int32 (*op_get_tssi_meas_dbv)(
		struct test_wlan_info *winfos,
		u_int32 band_idx,
		u_int32 wf_path,
		u_int32 *dbv_value);
	s_int32 (*op_set_ant_pwr_offset)(
		struct test_wlan_info *winfos,
		u_int32 band_idx,
		u_int32 ant_idx,
		u_int32 power_offset);
	s_int32 (*op_get_sleep_check)(
		struct test_wlan_info *winfos,
		u_int32 action,
		u_int32 *sleep_result);

	s_int32 (*op_at_cmd_get)(
		struct test_wlan_info *winfos,
		u_int32 key,
		u_int32 sub_key,
		u_int32 *result);
	s_int32 (*op_at_cmd_set)(
		struct test_wlan_info *winfos,
		u_int32 key,
		u_int32 value);

	s_int32 (*op_set_channel_switch_mode)(
		struct test_wlan_info *winfos,
		u_char band_idx,
		struct test_configuration *configs);
};

/*****************************************************************************
 *	Function declaration
 *****************************************************************************/

#endif /* __NET_ADAPTION_H__ */
