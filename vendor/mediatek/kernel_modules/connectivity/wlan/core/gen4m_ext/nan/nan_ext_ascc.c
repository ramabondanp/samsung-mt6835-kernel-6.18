/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

/*
 ** Id: /nan/nan_ext_ascc.c
 */

/*! \file   "nan_ext_ascc.c"
 *  \brief  This file defines the procedures handling AScC commands.
 *
 *    Detail description.
 */

/*******************************************************************************
 *                         C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */
#include "precomp.h"
#include "gl_os.h"
#include "gl_kal.h"
#include "gl_rst.h"
#if (CFG_EXT_VERSION == 1)
#include "gl_sys.h"
#endif
#include "wlan_lib.h"
#include "debug.h"
#include "wlan_oid.h"
#include "cnm_mem.h"
#include <linux/rtc.h>
#include <linux/kobject.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/net.h>


#include "nan_base.h"
#include "nanScheduler.h"
#include "nanRescheduler.h"
#include "nan_ext_ascc.h"
#include "nan_ext_fr.h"

#if CFG_SUPPORT_NAN_EXT

/* Parse command and set interval in FW, just leave code, just keep the code */
#define CHECK_DW 0

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define INVALID_SLOT_INDEX 0xFF /* arNdpEntry */

enum _ENUM_BAND_INDEX_T {
	NAN_EXT_BAND_2G4, /* 0 */
	NAN_EXT_BAND_5G, /* 1 */
	NAN_EXT_BAND_6G, /* 2 */
	NAN_EXT_NUM_2_BANDS = NAN_EXT_BAND_6G, /* 2 */
	NAN_EXT_NUM_3_BANDS, /* 3 */
	NAN_EXT_BAND_NOT_DEFINED, /* 4 */
	NAN_EXT_BAND_INVALID, /* 5 */
};

/**
 * (NAN_2G_IDX == NAN_EXT_BAND_2G4 && NAN_5G_IDX == NAN_EXT_BAND_5G &&
 *  NAN_6G_IDX == NAN_EXT_BAND_6G),
 * "Check _ENUM_BAND_INDEX_T".
 */

/* convert from _ENUM_BAND_INDEX_T(0-index) to ENUM_BAND (1-index) */
static const uint8_t bandTable[] = {
	[NAN_EXT_BAND_2G4] = BAND_2G4,
	[NAN_EXT_BAND_5G] = BAND_5G,
#if (CFG_SUPPORT_NAN_6G == 1)
	[NAN_EXT_BAND_6G] = BAND_6G,
#endif
};

/* convert from _ENUM_BAND_INDEX_T(0-index) to ENUM_BAND (0-index) */
static const enum NAN_BAND_IDX bandIdx[NAN_BAND_NUM] = {
	[NAN_EXT_BAND_2G4] = NAN_2G_IDX,
	[NAN_EXT_BAND_5G] = NAN_5G_IDX,
#if CFG_SUPPORT_WIFI_6G == 1
	[NAN_EXT_BAND_6G] = NAN_6G_IDX,
#endif
};

/* DW */
#define DW_ENTRY_BITMAP  \
	(BIT(CATEGORY_DW_2G) | BIT(CATEGORY_DW_5G) | BIT(CATEGORY_DW_6G))

/* FC */
#define FC_ENTRY_BITMAP  \
	(BIT(CATEGORY_FC_2G) | BIT(CATEGORY_FC_5G) | BIT(CATEGORY_FC_6G))

/* Social: FC (FAW), USD, SD */
#define SOCIAL_ENTRY_BITMAP  \
	(FC_ENTRY_BITMAP | \
	 BIT(CATEGORY_USD_2G) | BIT(CATEGORY_USD_5G) | \
	 BIT(CATEGORY_SD_2G) | BIT(CATEGORY_SD_5G))

/* AP (FAW) */
#define AP_ENTRY_BITMAP  \
	(BIT(CATEGORY_AP_2G) | BIT(CATEGORY_AP_5G) | BIT(CATEGORY_AP_6G))

/* NDP (FAW) */
#define NDP_ENTRY_BITMAP  \
	(BIT(CATEGORY_NDP_FAW_2G) | BIT(CATEGORY_NDP_FAW_5G) | \
	 BIT(CATEGORY_NDP_FAW_6G))

/*******************************************************************************
 *                             D A T A   T Y P E S
 *******************************************************************************
 */

/**
 * Save the whole structure to fill the check schedule response
 * struct sched_entry_dw {
 *	uint8_t channel; * 2.4G: 1~14; 5G: 1~196, 6G: 1~233 *
 *	uint16_t offset: 5; * unit: 16 TU, up to 31 (i.e., 496 TU) *
 *	uint16_t wakeup_interval: 4; * 256 << n *
 *	uint16_t beacon: 1; * whether to TX discovery beacon *
 *};
 *
 * struct sched_entry_faw {
 *	 * Including specified band, 4 types, 2/5/6Gx{FC} + FW scan
 *	 * NDP settings are merged to common part;
 *	 * AP settings are controlled by setting timeline to CNM
 *	 *
 *	uint8_t channel;
 *	uint32_t bitmap;
 *};
 *
 * Same structure by both SD and USD with 2 bands respectively
 * struct sched_entry_sd_usd {
 *	uint8_t channel;
 *	uint8_t timeout;
 *	uint8_t unsol_sdf_num: 4,
 *		interval: 4;
 *	uint32_t bitmap;
 *};
 *
 * struct sched_entry_ulw {
 *	* including specified band, 4 types, 2/5/6G ULW + passive scan *
 *	uint32_t start_time;
 *	uint32_t duration;
 *	uint32_t period;
 *	uint32_t countdown;
 *	uint8_t channel;
 *	uint8_t nan_present: 1;
 * };
 *
 * struct sched_entry_discovery {
 *	* including specified band, 4 types, 2/5/6G Discovery *
 *	uint8_t mscp_interval;
 * };
 */

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                   F U N C T I O N   D E C L A R A T I O N S
 *******************************************************************************
 */

static uint32_t nanDwEntryHandler(struct ADAPTER *prAdapter,
				  void *cmd,
				  const uint8_t *buf,
				  u_int8_t update);

static uint32_t nanFawEntryHandler(struct ADAPTER *prAdapter,
				   void *cmd,
				   const uint8_t *buf,
				   u_int8_t update);

static uint32_t nanUsdEntryHandler(struct ADAPTER *prAdapter,
				   void *cmd,
				   const uint8_t *buf,
				   u_int8_t update);

static uint32_t nanSdEntryHandler(struct ADAPTER *prAdapter,
				  void *cmd,
				  const uint8_t *buf,
				  u_int8_t update);

static uint32_t nanUlwEntryHandler(struct ADAPTER *prAdapter,
				   void *cmd,
				   const uint8_t *buf,
				   u_int8_t update);

static uint32_t nanDiscoveryEntryHandler(struct ADAPTER *prAdapter,
					 void *cmd,
					 const uint8_t *buf,
					 u_int8_t update);

static void nanAsccInitTimers(struct ADAPTER *prAdapter);

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

static const char * const pcCustomFawTag = "Ext";

static struct LINK g_rPendingReqList;

static struct custom_schedule_entry {
	uint8_t usage: 4, /* */
		data_tx_start_time: 2, /* 0: 0DW; 1: 1DW; 2: 2DW */
		ndp_idle_timer_paused: 1; /* 0: enable NDP idle timer */

	/* uint8_t src_mac[6]; TODO: currently only one local address */
	uint8_t dst_mac[6]; /**/
	uint32_t custom_schedule_entry;

	struct IE_NAN_ASCC_DW arDwEntry[NAN_EXT_NUM_3_BANDS];
	struct IE_NAN_ASCC_FAW arFcEntry[NAN_EXT_NUM_3_BANDS];
	/* Additional one for storing command given cluster ID */
	uint32_t u4NdpEntryConnSetBitmap;
	struct IE_NAN_ASCC_FAW arNdpEntry
				[NAN_EXT_NUM_3_BANDS][NAN_MAX_CONN_CFG + 1];
	struct IE_NAN_ASCC_FAW arApEntry[NAN_EXT_NUM_3_BANDS];
	struct IE_NAN_ASCC_FAW rFwScanEntry;
	struct IE_NAN_ASCC_USD arUsdEntry[NAN_EXT_NUM_2_BANDS];
	struct IE_NAN_ASCC_SD arSdEntry[NAN_EXT_NUM_2_BANDS];
	struct IE_NAN_ASCC_ULW arUlwEntry[NAN_EXT_NUM_3_BANDS];
	struct IE_NAN_ASCC_ULW rPassiveScanEntry;
	struct IE_NAN_ASCC_DISCOVERY arDiscoveryEntry[NAN_EXT_NUM_3_BANDS];
} gAsccRecord;

union schedule_entries {
	struct IE_NAN_ASCC_DW dw;	/* 4 bytes */
	struct IE_NAN_ASCC_FAW faw;	/* 6 bytes */
	struct IE_NAN_ASCC_USD usd;	/* 8 bytes */
	struct IE_NAN_ASCC_SD sd;	/* 8 bytes */
	struct IE_NAN_ASCC_ULW ulw;	/* 20 bytes */
	struct IE_NAN_ASCC_DISCOVERY discovery; /* 12 bytes */
};

struct NAN_SCHEDULE_ENTRY {
	const char *str; /* getScheduleEntryString() */
	enum _ENUM_BAND_INDEX_T band; /* getScheduleEntryBand() */
	size_t size; /* getScheduleEntrySize() */
	union schedule_entries default_sched_entry;
	uint32_t (* const handler)(struct ADAPTER *,
				   void *, /* cmd */
				   const uint8_t *,
				   u_int8_t);
	void *prScheduleEntry; /* getScheduleEntryPtr() */
};

static const struct NAN_SCHEDULE_ENTRY nanExtSchedEntry[] = {
	/* Table 6. Schedule entry for DW */
	[CATEGORY_DW_2G] = { /* 0 */
		.str = "2.4G DW",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_DW),
		.default_sched_entry = {
			.dw.schedule_category = CATEGORY_DW_2G,
			.dw.operation = NAN_SCHEDULE_ENTRY_ADD,
			.dw.start_offset = NAN_2G_DW_INDEX,
			.dw.ucOpChannel = NAN_2P4G_DISC_CHANNEL, /* 6 */
			.dw.dw_wakeup_interval = 1, /* 512 TUs */
			.dw.discovery_beacon_enabled = 1,
		},
		.handler = nanDwEntryHandler,
		.prScheduleEntry = &gAsccRecord.arDwEntry[NAN_EXT_BAND_2G4],
	},
	[CATEGORY_DW_5G] = { /* 3 */
		.str = "5G DW",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_DW),
		.default_sched_entry = {
			.dw.schedule_category = CATEGORY_DW_5G,
			.dw.operation = NAN_SCHEDULE_ENTRY_ADD,
			.dw.start_offset = NAN_5G_DW_INDEX,
			.dw.ucOpChannel = NAN_5G_HIGH_DISC_CHANNEL, /* 149 */
			.dw.dw_wakeup_interval = 1, /* 512 TUs */
			.dw.discovery_beacon_enabled = 1,
		},
		.handler = nanDwEntryHandler,
		.prScheduleEntry = &gAsccRecord.arDwEntry[NAN_EXT_BAND_5G],
	},
	[CATEGORY_DW_6G] = { /* 6 */
		.str = "6G DW",
		.band = NAN_EXT_BAND_6G,
		.size = sizeof(struct IE_NAN_ASCC_DW),
		.default_sched_entry = {
			.dw.schedule_category = CATEGORY_DW_6G,
			.dw.operation = NAN_SCHEDULE_ENTRY_ADD,
			/* TODO:
			 * .dw.start_offset =
			 * .dw.ucOpChannel =
			 * .dw.dw_wakeup_interval = 1,
			 * .dw.discovery_beacon_enabled = 1,
			 */
		},
		.handler = nanDwEntryHandler,
		.prScheduleEntry = &gAsccRecord.arDwEntry[NAN_EXT_BAND_6G],
	},

	/* Table 7. Schedule entry for FAW */
	[CATEGORY_FC_2G] = { /* 1 */
		.str = "2.4G FC",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			.faw.schedule_category = CATEGORY_FC_2G,
			.faw.operation = NAN_SCHEDULE_ENTRY_ADD,
			.faw.u4Bitmap = 0x0,
			.faw.ucOpChannel = NAN_2P4G_DISC_CHANNEL, /* 6 */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arFcEntry[NAN_EXT_BAND_2G4],
		/* struct IE_NAN_ASCC_FAW */
	},
	[CATEGORY_FC_5G] = { /* 4 */
		.str = "5G FC",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			.faw.schedule_category = CATEGORY_FC_5G,
			.faw.operation = NAN_SCHEDULE_ENTRY_ADD,
			.faw.u4Bitmap = 0x0,
			.faw.ucOpChannel = NAN_5G_HIGH_DISC_CHANNEL, /* 149 */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arFcEntry[NAN_EXT_BAND_5G],
	},
	[CATEGORY_FC_6G] = { /* 7 */
		.str = "6G FC",
		.band = NAN_EXT_BAND_6G,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			.faw.schedule_category = CATEGORY_FC_6G,
			.faw.operation = NAN_SCHEDULE_ENTRY_ADD,
			.faw.u4Bitmap = 0x0,
			/* TODO:
			 * .faw.ucOpChannel = NAN_5G_HIGH_DISC_CHANNEL, ?
			 */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arFcEntry[NAN_EXT_BAND_6G],
	},

	[CATEGORY_NDP_FAW_2G] = { /* 2 */
		.str = "2.4G NDP (FAW)",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			/* No need to pass command to FW */
			/* Reset per-peer NDL settings in driver */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arNdpEntry[NAN_EXT_BAND_2G4],
		/* struct IE_NAN_ASCC_FAW */
	},
	[CATEGORY_NDP_FAW_5G] = { /* 5 */
		.str = "5G NDP (FAW)",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			/* No need to pass command to FW */
			/* Reset per-peer NDL settings in driver */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arNdpEntry[NAN_EXT_BAND_5G],
	},
	[CATEGORY_NDP_FAW_6G] = { /* 8 */
		.str = "6G NDP (FAW)",
		.band = NAN_EXT_BAND_6G,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			/* No need to pass command to FW */
			/* Reset per-peer NDL settings in driver */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arNdpEntry[NAN_EXT_BAND_6G],
	},

	[CATEGORY_AP_2G] = { /* 9 */
		.str = "2.4G AP",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			/* No need to pass command to FW */
			/* Reset AIS bitmap settings in driver */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arApEntry[NAN_EXT_BAND_2G4],
	},
	[CATEGORY_AP_5G] = { /* 10 */
		.str = "5G AP",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			/* No need to pass command to FW */
			/* Reset AIS bitmap settings in driver */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arApEntry[NAN_EXT_BAND_5G],
	},
	[CATEGORY_AP_6G] = { /* 11 */
		.str = "6G AP",
		.band = NAN_EXT_BAND_6G,
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {
			/* No need to pass command to FW */
			/* Reset AIS bitmap settings in driver */
		},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.arApEntry[NAN_EXT_BAND_6G],
	},

	[CATEGORY_FW_TRIGGERED_SCAN] = { /* 17 */
		.str = "Firmware triggered scan",
		.band = NAN_EXT_BAND_NOT_DEFINED, /* Firmware triggered scan */
		.size = sizeof(struct IE_NAN_ASCC_FAW),
		.default_sched_entry = {/* TODO */},
		.handler = nanFawEntryHandler,
		.prScheduleEntry = &gAsccRecord.rFwScanEntry,
	},

	/* Table 8. Schedule entry for USD */
	[CATEGORY_USD_2G] = { /* 12 */
		.str = "2.4G USD",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_USD),
		.default_sched_entry = {
			/* Reset timeline in driver */
			/* Pass command to FW to update AScC context */
			/* TODO: apply proper default USD setting */
			.usd.schedule_category = CATEGORY_USD_2G,
			.usd.operation = NAN_SCHEDULE_ENTRY_ADD,
			.usd.u4Bitmap = 0x00000000,
			.usd.ucOpChannel = NAN_2P4G_DISC_CHANNEL,
			.usd.ucUsdTimeout = 0,
			.usd.number_unsoliciated_sdf = 0,
			.usd.usd_interval = 0,
		},
		.handler = nanUsdEntryHandler,
		.prScheduleEntry = &gAsccRecord.arUsdEntry[NAN_EXT_BAND_2G4],
	},
	[CATEGORY_USD_5G] = { /* 13 */
		.str = "5G USD",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_USD),
		.default_sched_entry = {
			/* Reset timeline in driver */
			/* Pass command to FW to update AScC context */
			/* TODO: apply proper default USD setting */
			.usd.schedule_category = CATEGORY_USD_2G,
			.usd.operation = NAN_SCHEDULE_ENTRY_ADD,
			.usd.u4Bitmap = 0x00000000,
			.usd.ucOpChannel = NAN_5G_HIGH_DISC_CHANNEL,
			.usd.ucUsdTimeout = 0,
			.usd.number_unsoliciated_sdf = 0,
			.usd.usd_interval = 0,
		},
		.handler = nanUsdEntryHandler,
		.prScheduleEntry = &gAsccRecord.arUsdEntry[NAN_EXT_BAND_5G],
	},

	/* Table 9. Schedule entry for SD */
	[CATEGORY_SD_2G] = { /* 14 */
		.str = "2.4G SD",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_SD),
		.default_sched_entry = {
			/* Reset timeline in driver */
			/* Pass command to FW to update AScC context */
			/* TODO: apply proper default SD setting */
			.sd.schedule_category = CATEGORY_SD_2G,
			.sd.operation = NAN_SCHEDULE_ENTRY_ADD,
			.sd.u4Bitmap = 0x00000000,
			.sd.ucOpChannel = NAN_2P4G_DISC_CHANNEL,
			.sd.number_unsoliciated_sdf = 0,
			.sd.sd_interval = 0,
			.sd.ucSdTimeout = 0,
		},
		.handler = nanSdEntryHandler,
		.prScheduleEntry = &gAsccRecord.arSdEntry[NAN_EXT_BAND_2G4],
	},
	[CATEGORY_SD_5G] = { /* 15 */
		.str = "5G SD",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_SD),
		.default_sched_entry = {
			/* Reset timeline in driver */
			/* Pass command to FW to update AScC context */
			.sd.schedule_category = CATEGORY_SD_5G,
			.sd.operation = NAN_SCHEDULE_ENTRY_ADD,
			.sd.u4Bitmap = 0x00000000,
			.sd.ucOpChannel = NAN_5G_HIGH_DISC_CHANNEL,
			.sd.number_unsoliciated_sdf = 0,
			.sd.sd_interval = 0,
			.sd.ucSdTimeout = 0,
		},
		.handler = nanSdEntryHandler,
		.prScheduleEntry = &gAsccRecord.arSdEntry[NAN_EXT_BAND_5G],
	},

	/* Table 10. Schedule entry for ULW */
	[CATEGORY_PASSIVE_SCAN] = { /* 16 */
		.str = "Passive scan",
		.band = NAN_EXT_BAND_NOT_DEFINED, /* TODO: Passive scan */
		.size = sizeof(struct IE_NAN_ASCC_ULW),
		.default_sched_entry = {/* TODO */},
		.handler = nanUlwEntryHandler,
		.prScheduleEntry = &gAsccRecord.rPassiveScanEntry,
	},
	[CATEGORY_ULW_2G] = { /* 18 */
		.str = "2.4G ULW",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_ULW),
		.default_sched_entry = {/* TODO */},
		.handler = nanUlwEntryHandler,
		.prScheduleEntry = &gAsccRecord.arUlwEntry[NAN_EXT_BAND_2G4],
	},
	[CATEGORY_ULW_5G] = { /* 19 */
		.str = "5G ULW",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_ULW),
		.default_sched_entry = {/* TODO */},
		.handler = nanUlwEntryHandler,
		.prScheduleEntry = &gAsccRecord.arUlwEntry[NAN_EXT_BAND_5G],
	},
	[CATEGORY_ULW_6G] = { /* 20 */
		.str = "6G ULW",
		.band = NAN_EXT_BAND_6G,
		.size = sizeof(struct IE_NAN_ASCC_ULW),
		.default_sched_entry = {/* TODO */},
		.handler = nanUlwEntryHandler,
		.prScheduleEntry = &gAsccRecord.arUlwEntry[NAN_EXT_BAND_6G],
	},

	/* v2.0 Table 11. Schedule entry for Discovery */
	[CATEGORY_DISCOVERY_2G] = { /* 21 */
		.str = "2.4G Common Discovery Schedule",
		.band = NAN_EXT_BAND_2G4,
		.size = sizeof(struct IE_NAN_ASCC_DISCOVERY),
		.default_sched_entry = {/* TODO */},
		.handler = nanDiscoveryEntryHandler,
		.prScheduleEntry =
			&gAsccRecord.arDiscoveryEntry[NAN_EXT_BAND_2G4],
	},
	[CATEGORY_DISCOVERY_5G] = { /* 22 */
		.str = "5G Common Discovery Schedule",
		.band = NAN_EXT_BAND_5G,
		.size = sizeof(struct IE_NAN_ASCC_DISCOVERY),
		.default_sched_entry = {/* TODO */},
		.handler = nanDiscoveryEntryHandler,
		.prScheduleEntry =
			&gAsccRecord.arDiscoveryEntry[NAN_EXT_BAND_5G],
	},
	[CATEGORY_DISCOVERY_6G] = { /* 23 */
		.str = "6G Common Discovery Schedule",
		.band = NAN_EXT_BAND_6G,
		.size = sizeof(struct IE_NAN_ASCC_DISCOVERY),
		.default_sched_entry = {/* TODO */},
		.handler = nanDiscoveryEntryHandler,
		.prScheduleEntry =
			&gAsccRecord.arDiscoveryEntry[NAN_EXT_BAND_6G],
	},
};

_Static_assert(ARRAY_SIZE(nanExtSchedEntry) <=
	       sizeof(gAsccRecord.custom_schedule_entry) * CHAR_BIT,
	       "Too many Schedule Entries");

/*******************************************************************************
 *                                 M A C R O S
 *******************************************************************************
 */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */

/* Convert back from dw_wakeup_interval to ucDwInterval.
 * ucDwInterval map to dw_wakeup_interval:
 *	ucDwInterval=1:  512TU,  dw_wakeup_interval = 1
 *	ucDwInterval=2:  1024TU, dw_wakeup_interval = 2
 *	ucDwInterval=4:  2048TU, dw_wakeup_interval = 3
 *	ucDwInterval=8:  4096TU, dw_wakeup_interval = 4
 *	ucDwInterval=16: 8192TU, dw_wakeup_interval = 5
 */
static uint8_t get_dw_interval(struct IE_NAN_ASCC_DW *prDw)
{
	/* NOTE: 0 of 256TU DW interval is not implemented yet */
	if (prDw->dw_wakeup_interval > 5 || prDw->dw_wakeup_interval == 0)
		return 1;
	return 0x1 << (prDw->dw_wakeup_interval - 1);
}

static u_int8_t NAN_BAND_IN_SAME_TIMELINE_BITMAP(enum ENUM_BAND eBand1Bitmap,
						 enum ENUM_BAND eBand2)
{
	if (eBand1Bitmap & BIT(eBand2))
		return TRUE;

#if (CFG_SUPPORT_NAN_6G == 1)
	if ((eBand1Bitmap & BIT(BAND_5G)) && eBand2 == BAND_6G)
		return TRUE;

	if ((eBand1Bitmap & BIT(BAND_6G)) && eBand2 == BAND_5G)
		return TRUE;
#endif

	return FALSE;
}

static const char *getScheduleEntryString(uint8_t category)
{
	if  (category < ARRAY_SIZE(nanExtSchedEntry))
		return nanExtSchedEntry[category].str;

	return "Invalid";
}

/* Note:  ENUM_BAND (BAND_2G4, BAND_5G, BAND_6G) */
/**
 * getScheduleEntryBand() - Get associated band of the schedule category
 * @category: of the schedule entry
 *
 * Return the band of the schedule entry (2.4, 5, 6 GHz) in 0-index
 * enum _ENUM_BAND_INDEX_T to be used for acceing array index in storage.
 *
 * Context:
 * NOTE, need to convert it to enum ENUM_BAND for some utility functions which
 * might use 1-index band argument.
 *
 * Return: the corresponding band associated with the schedule category,
 * or NAN_EXT_BAND_INVALID if out of range.
 */
enum _ENUM_BAND_INDEX_T getScheduleEntryBand(uint8_t category)
{
	if  (category < ARRAY_SIZE(nanExtSchedEntry))
		return nanExtSchedEntry[category].band;

	return NAN_EXT_BAND_INVALID;
}

static size_t getScheduleEntrySize(uint32_t schedule_entry_id)
{
	if (schedule_entry_id < ARRAY_SIZE(nanExtSchedEntry))
		return nanExtSchedEntry[schedule_entry_id].size;

	return 0;
}

/**
 * Caller can get the returned structure according to the mapping noted in
 * NAN_SCHEDULE_CATEGORY
 */
static void *getScheduleEntryPtr(uint32_t schedule_entry_id)
{
	if (schedule_entry_id < ARRAY_SIZE(nanExtSchedEntry))
		return nanExtSchedEntry[schedule_entry_id].prScheduleEntry;

	return NULL;
}

const char *schedule_category_included_str(uint32_t c, char *buf, uint32_t size)
{
	uint8_t i;
	uint32_t n = 0;
	char *end = buf + size;

	for (i = 0; i < 32; i++) {
		if (c & BIT(i))
			n += snprintf(buf + n, end - buf,
			"%u %s, ", i, getScheduleEntryString(i));
	}
	return buf;
}

const char *operation_str(uint8_t i)
{
	static const char * const operation_string[] = {
		[0] = "Add schedule",
		[1] = "Remove schedule",
		[2] = "Overwrite schedule",
		[3] = "Reset schedule",
		[4] = "Not changed",
		[5] = "Reserved",
		[6] = "Reserved",
		[7] = "Failed to change schedule",
	};

	if  (i < ARRAY_SIZE(operation_string))
		return operation_string[i];

	return "Invalid";
}

/**
 * Table 6. DW wakeup interval field
 * 0: 256 TU
 * 1: 512 TU
 * 2: 1024 TU
 * 3: 2048 TU
 * 4: 4096 TU
 * 5: 8192 TU
 * 6~14: reserved
 * 15: Do not wake up at DW
 */
static uint32_t calculate_dw_wakeup_interval(uint8_t dw_wakeup_interval)
{
	if (dw_wakeup_interval < 6) /* 512 * 2 ^ (n-1) */
		return (256U << dw_wakeup_interval);
	else if (dw_wakeup_interval == 0xF) /* Do not wake up at DW */
		return UINT_MAX;
	else /* Reserved */
		return 0;
}

#if (CHECK_DW == 1)
/* Parse command and set interval in FW, just leave code, just keep the code */
/**
 * is_slot_at_DW() - check whether given slot is a DW
 * @offset: range(0, 32) in the unit of 16TU
 * @dw_interval: [256, 512, 1024, 2048, 4096, 8192],
 * @slot: range(0, 512), in the unit of 16TU, representing up to 8192 TUs
 *
 * Return: TRUE if slot == offset + (dw_interval * k); else FALSE.
 */
uint32_t is_slot_at_DW(uint32_t offset, uint32_t dw_interval, uint32_t slot)
{
	uint32_t interval;

	interval = dw_interval / NAN_SLOT_INTERVAL; /* align all to 16 TUs */

	return slot >= offset && (slot - offset) % interval  == 0;
}

/**
 * is_slot_at_FAW() - check whether given slot is a FAW enabled slot
 * @bitmap: each bit means presence of timing of a NAN time slot
 * @slot: range(0, 512), in the unit of 16TU, representing up to 8192 TUs
 *
 * Return: TRUE if slot == offset + (dw_interval * k); else FALSE.
 */
uint32_t is_slot_at_FAW(uint32_t bitmap, uint32_t slot)
{
	return bitmap & NAN_SLOT_INDEX(slot);
}
#endif

/* schedule_category_bitmap: bitmap of schedule entries */
static u_int8_t isNanDwScheduleEntrySet(uint32_t schedule_category_bitmap)
{
	return !!(schedule_category_bitmap & DW_ENTRY_BITMAP);
}

static u_int8_t isNanFcScheduleEntrySet(uint32_t schedule_category_bitmap)
{
	return !!(schedule_category_bitmap & FC_ENTRY_BITMAP);
}

/* schedule_category_bitmap: bitmap of schedule entries */
static u_int8_t isNanSocialScheduleEntrySet(uint32_t schedule_category_bitmap)
{
	return !!(schedule_category_bitmap & SOCIAL_ENTRY_BITMAP);
}

/* schedule_category_bitmap: bitmap of schedule entries */
static u_int8_t isAisScheduleEntrySet(uint32_t schedule_category_bitmap)
{
	return !!(schedule_category_bitmap & AP_ENTRY_BITMAP);
}

/* schedule_category: bitmap of schedule entries */
static u_int8_t isNdpScheduleEntrySet(uint32_t schedule_category_bitmap)
{
	return !!(schedule_category_bitmap & NDP_ENTRY_BITMAP);
}

/* schedule_category: value (within enum NAN_SCHEDULE_CATEGORY) */
static u_int8_t isNanDwScheduleEntry(uint32_t schedule_category)
{
	if (unlikely(schedule_category >=
		     sizeof(gAsccRecord.custom_schedule_entry) * CHAR_BIT))
		return FALSE;

	return isNanDwScheduleEntrySet(BIT(schedule_category));
}

/* FC, USD, SD */
/* schedule_category: value (within enum NAN_SCHEDULE_CATEGORY) */
static u_int8_t isNanSocialScheduleEntry(uint32_t schedule_category)
{
	if (unlikely(schedule_category >=
		     sizeof(gAsccRecord.custom_schedule_entry) * CHAR_BIT))
		return FALSE;

	return isNanSocialScheduleEntrySet(BIT(schedule_category));
}

/* schedule_category: value (within enum NAN_SCHEDULE_CATEGORY) */
static u_int8_t isAisScheduleEntry(uint32_t schedule_category)
{
	if (unlikely(schedule_category >=
		     sizeof(gAsccRecord.custom_schedule_entry) * CHAR_BIT))
		return FALSE;

	return isAisScheduleEntrySet(BIT(schedule_category));
}

/* schedule_category: value (within enum NAN_SCHEDULE_CATEGORY) */
static u_int8_t isNdpScheduleEntry(uint32_t schedule_category)
{
	if (unlikely(schedule_category >=
		     sizeof(gAsccRecord.custom_schedule_entry) * CHAR_BIT))
		return FALSE;

	return isNdpScheduleEntrySet(BIT(schedule_category));
}

static u_int8_t isPsUsage(uint8_t usage)
{
	return usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
	       usage == NAN_SCHEDULE_USAGE_APNAN_PS ||
	       usage == NAN_SCHEDULE_USAGE_ASCC_PS_FR ||
	       usage == NAN_SCHEDULE_USAGE_APNAN_PS_FR;
}

static u_int8_t isFrUsage(uint8_t usage)
{
	return usage == NAN_SCHEDULE_USAGE_FR ||
	       usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
	       usage == NAN_SCHEDULE_USAGE_APNAN_PS ||
	       usage == NAN_SCHEDULE_USAGE_ASCC_PS_FR ||
	       usage == NAN_SCHEDULE_USAGE_APNAN_PS_FR;
}

static void nanUpdateDw(struct IE_NAN_ASCC_DW *dw)
{
	struct IE_NAN_ASCC_DW *pDw;
	enum _ENUM_BAND_INDEX_T band;

	band = getScheduleEntryBand(dw->schedule_category);
	if (band >= ARRAY_SIZE(gAsccRecord.arDwEntry))
		return;

	gAsccRecord.custom_schedule_entry |= BIT(dw->schedule_category);
	DBGLOG(NAN, DEBUG, "set %u, custom_schedule_entry=0x%08x\n",
	       dw->schedule_category,
	       gAsccRecord.custom_schedule_entry);

	pDw = &gAsccRecord.arDwEntry[band];
	/* TODO: write default if not set */
	kalMemCopy(pDw, dw, sizeof(*dw));

	if (pDw->dw_wakeup_interval == 0)
		DBGLOG(NAN, WARN, "unsupported DW interval %u",
		       pDw->dw_wakeup_interval);
	if (pDw->dw_wakeup_interval == 0xF)
		DBGLOG(NAN, WARN, "DW interval %u supported?",
		       pDw->dw_wakeup_interval);

	DBGLOG(NAN, DEBUG,
	       "Update DW[%u] ch=%u, offset=%u, interval=%u, beacon=%u\n",
	       band, pDw->ucOpChannel, pDw->start_offset,
	       pDw->dw_wakeup_interval, pDw->discovery_beacon_enabled);
}

static void nanUpdateFaw(struct ADAPTER *prAdapter,
			 uint8_t *peerNMI,
			 struct IE_NAN_ASCC_FAW *faw)
{
	struct IE_NAN_ASCC_FAW *pFaw = NULL;
	enum _ENUM_BAND_INDEX_T band;
	const char *type = NULL;

	band = getScheduleEntryBand(faw->schedule_category);
	if (band >= ARRAY_SIZE(gAsccRecord.arFcEntry))
		return;

	gAsccRecord.custom_schedule_entry |= BIT(faw->schedule_category);
	DBGLOG(NAN, DEBUG, "set %u, custom_schedule_entry=0x%08x\n",
	       faw->schedule_category,
	       gAsccRecord.custom_schedule_entry);

	if (isAisScheduleEntry(faw->schedule_category)) {
		/* TODO: write default if not set */
		pFaw = &gAsccRecord.arApEntry[band];
		type = "AP";
	} else if (isNdpScheduleEntry(faw->schedule_category)) {
		uint32_t r;
		struct _NAN_NDL_INSTANCE_T *prNDL;
		uint8_t aucClusterId[MAC_ADDR_LEN] = {0};
		uint8_t ucIndex = INVALID_SLOT_INDEX;

		r = nanDevGetClusterId(prAdapter, aucClusterId);
		if (r == WLAN_STATUS_SUCCESS &&
		    EQUAL_MAC_ADDR(peerNMI, aucClusterId)) {
			ucIndex = NAN_MAX_CONN_CFG;
		} else {
			prNDL = nanDataUtilSearchNdlByMac(prAdapter, peerNMI);
			if (prNDL) {
				ucIndex = prNDL->ucIndex;
			} else {
				DBGLOG(NAN, WARN,
				       "No peer found %02x:%02x:%02x:%02x:%02x:%02x",
				       peerNMI[0], peerNMI[1], peerNMI[2],
				       peerNMI[3], peerNMI[4], peerNMI[5]);
			}
		}

		if (ucIndex != INVALID_SLOT_INDEX) {
			gAsccRecord.u4NdpEntryConnSetBitmap |= BIT(ucIndex);
			pFaw = &gAsccRecord.arNdpEntry[band][ucIndex];
			type = "NDP";
		}
	} else if (isNanSocialScheduleEntry(faw->schedule_category)) { /* FC */
		pFaw = &gAsccRecord.arFcEntry[band];
		type = "FC";
	}

	if (!pFaw)
		return;

	kalMemCopy(pFaw, faw, sizeof(*faw));

	DBGLOG(NAN, DEBUG, "Update %s FAW [%u] ch=%u, bitmap=0x%08x\n",
	       type, band, pFaw->ucOpChannel, pFaw->u4Bitmap);
}

static void nanExcludeAisSlots(struct ADAPTER *prAdapter,
			       enum ENUM_BAND eCustBand, uint32_t *u4Bitmap)
{
	enum ENUM_BAND eAisBandBitmap = 0; /* bitmap of 1-index */
	enum ENUM_BAND eBand;
	union _NAN_BAND_CHNL_CTRL rChnlInfo;
	uint32_t u4SlotBitmap;
	uint32_t u4PhyTypeSet;

	for (eBand = BAND_2G4; eBand < BAND_NUM; eBand++) {
		if (nanSchedGetConnChnlUsage(prAdapter, NETWORK_TYPE_AIS, eBand,
					NULL, &rChnlInfo, &u4SlotBitmap,
					&u4PhyTypeSet) == WLAN_STATUS_SUCCESS) {
			eAisBandBitmap |= BIT(eBand);
			DBGLOG(NAN, DEBUG,
			       "Check band:%u vs. AIS: chnl:%u b:%u butmap:0x%08x\n",
			       eCustBand, rChnlInfo.u4PrimaryChnl,
			       eBand, u4SlotBitmap);
		}
	}

	if (nanGetTimelineNum(prAdapter) == 1 ||
	    NAN_BAND_IN_SAME_TIMELINE_BITMAP(eAisBandBitmap, eCustBand)) {
		DBGLOG(NAN, INFO, "Update 0x%08x => 0x%08x\n", *u4Bitmap,
		       *u4Bitmap & ~u4SlotBitmap);
		*u4Bitmap &= ~u4SlotBitmap;
	}
}

static void nanAsccClearUsd(struct ADAPTER *prAdapter)
{
	uint8_t buf[NAN_MAX_EXT_DATA_SIZE] = {};
	struct IE_NAN_ASCC_CMD *c = (struct IE_NAN_ASCC_CMD *)buf;
	struct IE_NAN_ASCC_USD *prUsd; /* 8 bytes */
	struct IE_NAN_ASCC_SD *prSd; /* 8 bytes */
	uint8_t uc2Gchannel = g_r2gDwChnl.u4PrimaryChnl;
	uint8_t uc5Gchannel = g_r5gDwChnl.u4PrimaryChnl;
	size_t szSize = sizeof(struct IE_NAN_ASCC_CMD) +
		sizeof(struct IE_NAN_ASCC_USD) * 2 +
		sizeof(struct IE_NAN_ASCC_SD) * 2;

	c->ucNanOui = NAN_ASCC_CMD_OUI;
	c->u2Length = szSize - ASCC_CMD_HDR_LEN;
	c->ucMajorVersion = 2;
	c->ucMinorVersion = 1;
	c->ucRequestId = 0;
	c->type = NAN_ASCC_PACKET_REQUEST;
	c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
	c->usage = NAN_SCHEDULE_USAGE_GENERAL;
	COPY_MAC_ADDR(c->aucDestNMIAddr, gAsccRecord.dst_mac);
	c->schedule_confirm_handshake_required = FALSE;
	c->data_transmission_start_timing = 0;
	c->band_preference = NAN_SCHEDULE_BAND_PREF_6G;
	c->ndp_idle_timer_paused = FALSE; /* NDP disconnect after timeout */
	c->u4Category = BIT(CATEGORY_USD_2G) | BIT(CATEGORY_USD_5G) |
			    BIT(CATEGORY_SD_2G) | BIT(CATEGORY_SD_5G);

	/* 0x0C, 0x00, 0x00, 0x00, 0x00, uc2Gchannel, 0x00, 0x18, */
	prUsd = (struct IE_NAN_ASCC_USD *)c->aucEntry;
	prUsd->schedule_category = CATEGORY_USD_2G;
	prUsd->operation = NAN_SCHEDULE_ENTRY_ADD;
	prUsd->u4Bitmap = 0;
	prUsd->ucOpChannel = uc2Gchannel;
	prUsd->ucUsdTimeout = 0;
	prUsd->number_unsoliciated_sdf = 8;
	prUsd->usd_interval = 1;

	/* 0x0D, 0x00, 0x00, 0x00, 0x00, uc5Gchannel, 0x00, 0x18, */
	prUsd++;
	prUsd->schedule_category = CATEGORY_USD_5G;
	prUsd->operation = NAN_SCHEDULE_ENTRY_ADD;
	prUsd->u4Bitmap = 0;
	prUsd->ucOpChannel = uc5Gchannel;
	prUsd->ucUsdTimeout = 0;
	prUsd->number_unsoliciated_sdf = 8;
	prUsd->usd_interval = 1;

	/* 0x0E, 0x00, 0x00, 0x00, 0x00, uc2Gchannel, 0x18, 0x00, */
	prUsd++;
	prSd = (struct IE_NAN_ASCC_SD *)prUsd;
	*prSd = gAsccRecord.arSdEntry[NAN_EXT_BAND_2G4];

	/* 0x0F, 0x00, 0x00, 0x00, 0x00, uc5Gchannel, 0x18, 0x00, */
	prSd++;
	*prSd = gAsccRecord.arSdEntry[NAN_EXT_BAND_5G];

	nanProcessASCC(prAdapter, buf, szSize);
}

static void nanAsccClearUsdSd(struct ADAPTER *prAdapter)
{
	uint8_t buf[NAN_MAX_EXT_DATA_SIZE] = {};
	struct IE_NAN_ASCC_CMD *c = (struct IE_NAN_ASCC_CMD *)buf;
	struct IE_NAN_ASCC_USD *prUsd; /* 8 bytes */
	struct IE_NAN_ASCC_SD *prSd; /* 8 bytes */
	uint8_t uc2Gchannel = g_r2gDwChnl.u4PrimaryChnl;
	uint8_t uc5Gchannel = g_r5gDwChnl.u4PrimaryChnl;
	size_t szSize = sizeof(struct IE_NAN_ASCC_CMD) +
		sizeof(struct IE_NAN_ASCC_USD) * 2 +
		sizeof(struct IE_NAN_ASCC_SD) * 2;

	c->ucNanOui = NAN_ASCC_CMD_OUI;
	c->u2Length = sizeof(struct IE_NAN_ASCC_CMD) - ASCC_CMD_HDR_LEN;
	c->ucMajorVersion = 2;
	c->ucMinorVersion = 1;
	c->ucRequestId = 0;
	c->type = NAN_ASCC_PACKET_REQUEST;
	c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
	c->usage = NAN_SCHEDULE_USAGE_GENERAL;
	COPY_MAC_ADDR(c->aucDestNMIAddr, gAsccRecord.dst_mac);
	c->schedule_confirm_handshake_required = FALSE;
	c->data_transmission_start_timing = 0;
	c->band_preference = NAN_SCHEDULE_BAND_PREF_6G;
	c->ndp_idle_timer_paused = FALSE; /* NDP disconnect after timeout */
	c->u4Category = BIT(CATEGORY_USD_2G) | BIT(CATEGORY_USD_5G) |
			    BIT(CATEGORY_SD_2G) | BIT(CATEGORY_SD_5G);

	/* 0x0C, 0x00, 0x00, 0x00, 0x00, uc2Gchannel, 0x00, 0x18, */
	prUsd = (struct IE_NAN_ASCC_USD *)c->aucEntry;
	prUsd->schedule_category = CATEGORY_USD_2G;
	prUsd->operation = NAN_SCHEDULE_ENTRY_ADD;
	prUsd->u4Bitmap = 0;
	prUsd->ucOpChannel = uc2Gchannel;
	prUsd->ucUsdTimeout = 0;
	prUsd->number_unsoliciated_sdf = 8;
	prUsd->usd_interval = 1;

	/* 0x0D, 0x00, 0x00, 0x00, 0x00, uc5Gchannel, 0x00, 0x18, */
	prUsd++;
	prUsd->schedule_category = CATEGORY_USD_5G;
	prUsd->operation = NAN_SCHEDULE_ENTRY_ADD;
	prUsd->u4Bitmap = 0;
	prUsd->ucOpChannel = uc5Gchannel;
	prUsd->ucUsdTimeout = 0;
	prUsd->number_unsoliciated_sdf = 8;
	prUsd->usd_interval = 1;

	/* 0x0E, 0x00, 0x00, 0x00, 0x00, uc2Gchannel, 0x18, 0x00, */
	prUsd++;
	prSd = (struct IE_NAN_ASCC_SD *)prUsd;
	prSd->schedule_category = CATEGORY_SD_2G;
	prSd->operation = NAN_SCHEDULE_ENTRY_ADD;
	prSd->u4Bitmap = 0;
	prSd->ucOpChannel = uc2Gchannel;
	prSd->number_unsoliciated_sdf = 8;
	prSd->sd_interval = 1;
	prSd->ucSdTimeout = 0;

	/* 0x0F, 0x00, 0x00, 0x00, 0x00, uc5Gchannel, 0x18, 0x00, */
	prSd++;
	prSd->schedule_category = CATEGORY_SD_5G;
	prSd->operation = NAN_SCHEDULE_ENTRY_ADD;
	prSd->u4Bitmap = 0;
	prSd->ucOpChannel = uc5Gchannel;
	prSd->number_unsoliciated_sdf = 8;
	prSd->sd_interval = 1;
	prSd->ucSdTimeout = 0;

	nanProcessASCC(prAdapter, buf, szSize);
}

static void nanAsccStopUsdTimer(struct ADAPTER *prAdapter)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);

	if (prScheduler && prScheduler->fgTimerInit)
		cnmTimerStopTimer(prAdapter, &prScheduler->rUsdTimer);
}

static void nanAsccStartUsdTimer(struct ADAPTER *prAdapter,
				 uint32_t u4Timeout)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);

	if (prScheduler) {
		if (!prScheduler->fgTimerInit)
			nanAsccInitTimers(prAdapter);
		cnmTimerStopTimer(prAdapter, &prScheduler->rUsdTimer);
		if (u4Timeout != 0 && u4Timeout != 255)
			cnmTimerStartTimer(prAdapter,
				   &prScheduler->rUsdTimer,
				   SEC_TO_MSEC(u4Timeout));
	}
}

static void nanAsccStopSdTimer(struct ADAPTER *prAdapter)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);

	if (prScheduler && prScheduler->fgTimerInit)
		cnmTimerStopTimer(prAdapter, &prScheduler->rSdTimer);
}

static void nanAsccStartSdTimer(struct ADAPTER *prAdapter,
				uint32_t u4Timeout)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);

	if (prScheduler) {
		if (!prScheduler->fgTimerInit)
			nanAsccInitTimers(prAdapter);
		cnmTimerStopTimer(prAdapter, &prScheduler->rSdTimer);
		if (u4Timeout != 0 && u4Timeout != 255)
			cnmTimerStartTimer(prAdapter,
				   &prScheduler->rSdTimer,
				   SEC_TO_MSEC(u4Timeout));
	}
}

static void nanUsdTimeout(struct ADAPTER *prAdapter, unsigned long ulParam)
{
	struct IE_NAN_ASCC_SD *pSd;
	uint32_t u4SdTimeout = 0;

	DBGLOG(NAN, INFO, "USD Timeout, nanOn:%d\n",
		prAdapter->fgIsNANRegistered);

	if (!prAdapter->fgIsNANRegistered)
		return;

	gAsccRecord.custom_schedule_entry &=
		~(BIT(CATEGORY_USD_2G) | BIT(CATEGORY_USD_5G));
	nanAsccClearUsd(prAdapter);

	if (gAsccRecord.custom_schedule_entry & BIT(CATEGORY_SD_5G)) {
		pSd = &gAsccRecord.arSdEntry[NAN_EXT_BAND_5G];
		u4SdTimeout = pSd->ucSdTimeout;
	} else if (gAsccRecord.custom_schedule_entry & BIT(CATEGORY_SD_2G)) {
		pSd = &gAsccRecord.arSdEntry[NAN_EXT_BAND_2G4];
		u4SdTimeout = pSd->ucSdTimeout;
	}

	if (u4SdTimeout && u4SdTimeout != 255) {
		DBGLOG(NAN, INFO, "Start SD Timer: %u\n", u4SdTimeout);
		nanAsccStartSdTimer(prAdapter, u4SdTimeout);
	}
}

static void nanSdTimeout(struct ADAPTER *prAdapter, unsigned long ulParam)
{
	DBGLOG(NAN, INFO, "SD Timeout, nanOn:%d\n",
		prAdapter->fgIsNANRegistered);

	if (!prAdapter->fgIsNANRegistered)
		return;

	gAsccRecord.custom_schedule_entry &=
		~(BIT(CATEGORY_SD_2G) | BIT(CATEGORY_SD_5G));
	nanAsccClearUsdSd(prAdapter);
}

static void nanAsccInitTimers(struct ADAPTER *prAdapter)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);

	if (prScheduler && !prScheduler->fgTimerInit) {
		cnmTimerInitTimer(prAdapter, &prScheduler->rUsdTimer,
				  nanUsdTimeout, 0);
		cnmTimerInitTimer(prAdapter, &prScheduler->rSdTimer,
				  nanSdTimeout, 0);
		prScheduler->fgTimerInit = TRUE;
	}
}

static void nanUpdateUsd(struct ADAPTER *prAdapter, struct IE_NAN_ASCC_USD *usd)
{
	struct IE_NAN_ASCC_USD *pUsd;
	enum _ENUM_BAND_INDEX_T band;
	union _NAN_BAND_CHNL_CTRL rP2p5gChnlInfo;
	union _NAN_BAND_CHNL_CTRL rAis5gChnlInfo;

	band = getScheduleEntryBand(usd->schedule_category);
	if (band >= ARRAY_SIZE(gAsccRecord.arUsdEntry))
		return;

	if (usd->ucOpChannel != g_r5gDwChnl.u4PrimaryChnl) {
		DBGLOG(NAN, INFO, "Skip USD ch=%u != r5gDwChnl=%u\n",
		       usd->ucOpChannel, g_r5gDwChnl.u4PrimaryChnl);
		return;
	}

	/* If P2P or AIS concurrent, do not set USD */
	rP2p5gChnlInfo = nanGetActiveChnl(prAdapter, NETWORK_TYPE_P2P, BAND_5G);
	rAis5gChnlInfo = nanGetActiveChnl(prAdapter, NETWORK_TYPE_AIS, BAND_5G);
	if (usd->u4Bitmap && rP2p5gChnlInfo.u4PrimaryChnl) {
		DBGLOG(NAN, INFO,
		       "Skip enable USD ch=%u %02x-%02x-%02x-%02x P2P=%u AIS=%u\n",
		       usd->ucOpChannel,
		       usd->byte[0], usd->byte[1], usd->byte[2], usd->byte[3],
		       rP2p5gChnlInfo.u4PrimaryChnl,
		       rAis5gChnlInfo.u4PrimaryChnl);
		return;
	}

	gAsccRecord.custom_schedule_entry |= BIT(usd->schedule_category);
	DBGLOG(NAN, DEBUG, "set %u, custom_schedule_entry=0x%08x\n",
	       usd->schedule_category,
	       gAsccRecord.custom_schedule_entry);

	nanExcludeAisSlots(prAdapter, bandTable[band], &usd->u4Bitmap);
	pUsd = &gAsccRecord.arUsdEntry[band];
	kalMemCopy(pUsd, usd, sizeof(*usd));

	if (band == NAN_EXT_BAND_5G) {
		nanAsccStartUsdTimer(prAdapter, pUsd->ucUsdTimeout);
	} else if (band == NAN_EXT_BAND_2G4 &&
		   !(gAsccRecord.custom_schedule_entry & BIT(CATEGORY_USD_5G))) {
		nanAsccStartUsdTimer(prAdapter, pUsd->ucUsdTimeout);
	}

	DBGLOG(NAN, DEBUG,
	       "Update USD[%u] ch=%u, timeout=%u, num=%u, interval=%u, bitmap=0x%08x\n",
	       band, pUsd->ucOpChannel, pUsd->ucUsdTimeout,
	       pUsd->number_unsoliciated_sdf,
	       pUsd->usd_interval, pUsd->u4Bitmap);
}

static void nanUpdateSd(struct ADAPTER *prAdapter, struct IE_NAN_ASCC_SD *sd)
{
	struct IE_NAN_ASCC_SD *pSd;
	enum _ENUM_BAND_INDEX_T band;
	union _NAN_BAND_CHNL_CTRL rP2p5gChnlInfo;
	union _NAN_BAND_CHNL_CTRL rAis5gChnlInfo;

	band = getScheduleEntryBand(sd->schedule_category);
	if (band >= ARRAY_SIZE(gAsccRecord.arSdEntry))
		return;

	if (sd->ucOpChannel != g_r5gDwChnl.u4PrimaryChnl) {
		DBGLOG(NAN, INFO, "Skip SD ch=%u != r5gDwChnl=%u\n",
		       sd->ucOpChannel, g_r5gDwChnl.u4PrimaryChnl);
		return;
	}

	/* If P2P or AIS concurrent, do not set SD */
	rP2p5gChnlInfo = nanGetActiveChnl(prAdapter, NETWORK_TYPE_P2P, BAND_5G);
	rAis5gChnlInfo = nanGetActiveChnl(prAdapter, NETWORK_TYPE_AIS, BAND_5G);
	if (sd->u4Bitmap && rP2p5gChnlInfo.u4PrimaryChnl) {
		DBGLOG(NAN, INFO,
		       "Skip enable SD ch=%u %02x-%02x-%02x-%02x P2P=%u AIS=%u\n",
		       sd->ucOpChannel,
		       sd->byte[0], sd->byte[1], sd->byte[2], sd->byte[3],
		       rP2p5gChnlInfo.u4PrimaryChnl,
		       rAis5gChnlInfo.u4PrimaryChnl);
		return;
	}

	gAsccRecord.custom_schedule_entry |= BIT(sd->schedule_category);
	DBGLOG(NAN, DEBUG, "set %u, custom_schedule_entry=0x%08x\n",
	       sd->schedule_category,
	       gAsccRecord.custom_schedule_entry);

	nanExcludeAisSlots(prAdapter, bandTable[band], &sd->u4Bitmap);
	pSd = &gAsccRecord.arSdEntry[band];
	kalMemCopy(pSd, sd, sizeof(*sd));

	if (band == NAN_EXT_BAND_5G) {
		nanAsccStartSdTimer(prAdapter, pSd->ucSdTimeout);
	} else if (band == NAN_EXT_BAND_2G4 &&
		   !(gAsccRecord.custom_schedule_entry & BIT(CATEGORY_SD_5G))) {
		nanAsccStartSdTimer(prAdapter, pSd->ucSdTimeout);
	}

	DBGLOG(NAN, DEBUG,
	       "Update SD[%u] ch=%u, timeout=%u, num=%u, interval=%u, bitmap=0x%08x\n",
	       band, pSd->ucOpChannel, pSd->ucSdTimeout,
	       pSd->number_unsoliciated_sdf,
	       pSd->sd_interval, pSd->u4Bitmap);
}

static void nanAsccFrGetLocalPeerNmi(struct ADAPTER *prAdapter,
				     struct IE_NAN_ASCC_CMD *ascc_cmd,
				     uint8_t **ppucLocalNmi,
				     uint8_t **ppucPeerNmi)
{
	uint8_t aucLocalNmi[MAC_ADDR_LEN] = {0};
	uint8_t *pucLocalNmi = ascc_cmd->aucSrcNMIAddr;
	uint8_t *pucPeerNMI = ascc_cmd->aucDestNMIAddr;

	if (isFrUsage(ascc_cmd->usage)) {
		nanGetLocalNmi(prAdapter, aucLocalNmi);

		/* may in reversed order */
		if (EQUAL_MAC_ADDR(aucLocalNmi, ascc_cmd->aucDestNMIAddr)) {
			pucPeerNMI = ascc_cmd->aucSrcNMIAddr;
			pucLocalNmi = ascc_cmd->aucDestNMIAddr;
		}

		DBGLOG(NAN, DEBUG,
		       "Local NMI: %02x:%02x:%02x:%02x:%02x:%02x, Peer NMI: %02x:%02x:%02x:%02x:%02x:%02x",
		       pucLocalNmi[0], pucLocalNmi[1], pucLocalNmi[2],
		       pucLocalNmi[3], pucLocalNmi[4], pucLocalNmi[5],
		       pucPeerNMI[0], pucPeerNMI[1], pucPeerNMI[2],
		       pucPeerNMI[3], pucPeerNMI[4], pucPeerNMI[5]);
	}

	if (ppucLocalNmi)
		*ppucLocalNmi = pucLocalNmi;

	if (ppucPeerNmi)
		*ppucPeerNmi = pucPeerNMI;
}

static void nanUpdateUlw(struct IE_NAN_ASCC_ULW *ulw)
{
	struct IE_NAN_ASCC_ULW *pUlw;
	enum _ENUM_BAND_INDEX_T band;

	band = getScheduleEntryBand(ulw->schedule_category);
	if (band >= ARRAY_SIZE(gAsccRecord.arUlwEntry))
		return;

	gAsccRecord.custom_schedule_entry |= BIT(ulw->schedule_category);
	DBGLOG(NAN, DEBUG, "set %u, custom_schedule_entry=0x%08x\n",
	       ulw->schedule_category,
	       gAsccRecord.custom_schedule_entry);

	pUlw = &gAsccRecord.arUlwEntry[band];
	kalMemCopy(pUlw, ulw, sizeof(*ulw));

	DBGLOG(NAN, DEBUG,
	       "Update ULW[%u] start=%u, duration=%u, period=%u, countdown=%u, channel=%u, persent=%u\n",
	       band, pUlw->u4StartingTime, pUlw->u4Duration, pUlw->u4Period,
	       pUlw->u4Countdown, pUlw->ucOpChannel, pUlw->u2NanPresent);
}

static void nanUpdateDiscovery(struct IE_NAN_ASCC_DISCOVERY *disc)
{
	struct IE_NAN_ASCC_DISCOVERY *pDisc;
	enum _ENUM_BAND_INDEX_T band;

	band = getScheduleEntryBand(disc->schedule_category);
	if (band >= ARRAY_SIZE(gAsccRecord.arUlwEntry))
		return;

	gAsccRecord.custom_schedule_entry |= BIT(disc->schedule_category);
	DBGLOG(NAN, DEBUG, "set %u, custom_schedule_entry=0x%08x\n",
	       disc->schedule_category,
	       gAsccRecord.custom_schedule_entry);

	pDisc = &gAsccRecord.arDiscoveryEntry[band];
	kalMemCopy(pDisc, disc, sizeof(*disc));

	DBGLOG(NAN, DEBUG,
	       "Update Discovery[%u] mscp_interval=%u\n",
	       band, pDisc->ucMscpInterval);
}

static uint32_t nanDwEntryHandler(struct ADAPTER *prAdapter,
				  void *cmd,
				  const uint8_t *buf,
				  u_int8_t update)
{
	struct IE_NAN_ASCC_DW *dw;
	enum _ENUM_BAND_INDEX_T band;
	uint32_t interval;
	enum ENUM_SCAN_STATE eCurrentState;

	eCurrentState = prAdapter->rWifiVar.rScanInfo.eCurrentState;

	DBGLOG(NAN, DEBUG, "Parsing DW schedule entry, consuming %zu bytes\n",
	       sizeof(struct IE_NAN_ASCC_DW));
	DBGLOG_HEX(NAN, DEBUG, buf, sizeof(struct IE_NAN_ASCC_DW));

	dw = (struct IE_NAN_ASCC_DW *)buf;

	DBGLOG(NAN, DEBUG, "Schedule category: %u (%s)\n",
	       dw->schedule_category,
	       getScheduleEntryString(dw->schedule_category));
	DBGLOG(NAN, DEBUG, "Operation: %u (%s)\n",
	       dw->operation,
	       operation_str(dw->operation));
	DBGLOG(NAN, DEBUG, "Start offset: %u (%u TU)\n",
	       dw->start_offset,
	       dw->start_offset * 16); /* TODO */
	DBGLOG(NAN, DEBUG, "Channel: %u\n",
	       dw->ucOpChannel);
	DBGLOG(NAN, DEBUG, "DW wakeup interval: %u, (%u TUs)\n",
	       dw->dw_wakeup_interval,
	       calculate_dw_wakeup_interval(dw->dw_wakeup_interval));
	if (eCurrentState != SCAN_STATE_IDLE && dw->dw_wakeup_interval != 1) {
		DBGLOG(NAN, DEBUG,
		       "Auto correct to DW=1 in scanning, set DW=%u after scan",
		       get_dw_interval(dw));
		nanAsccSetBackupCustomizedDw(prAdapter, get_dw_interval(dw));
		dw->dw_wakeup_interval = 1;
	}
	DBGLOG(NAN, DEBUG, "Discovery beacon enabled: %u\n",
	       dw->discovery_beacon_enabled);

	interval = calculate_dw_wakeup_interval(dw->dw_wakeup_interval);
	band = getScheduleEntryBand(dw->schedule_category);
	/* TODO: currently only take interval into account */
	if (interval <= NAN_TOTAL_SLOT_WINDOWS * NAN_SLOT_INTERVAL) {
		if (update)
			nanUpdateDw(dw);
	} else {
		DBGLOG(NAN, WARN, "interval=%u > bound %u\n",
		       interval,
		       NAN_TOTAL_SLOT_WINDOWS * NAN_SLOT_INTERVAL);
	}

	return sizeof(struct IE_NAN_ASCC_DW);
}

static uint32_t nanFawEntryHandler(struct ADAPTER *prAdapter,
				   void *cmd,
				   const uint8_t *buf,
				   u_int8_t update)
{
	struct IE_NAN_ASCC_FAW *faw;
	enum _ENUM_BAND_INDEX_T band;
	uint32_t u4Bitmap;
	uint32_t category;
	uint8_t *localNMI = NULL;
	uint8_t *peerNMI = NULL;
	struct IE_NAN_EXT_COMMON_HEADER *h;
	struct IE_NAN_ASCC_CMD *ascc_cmd;
#if CFG_SUPPORT_WIFI_6G == 1
	size_t szMaxBandNum = NAN_EXT_NUM_3_BANDS;
#else
	size_t szMaxBandNum = NAN_EXT_NUM_2_BANDS;
#endif

	DBGLOG(NAN, DEBUG, "Parsing FAW schedule entry, consuming %zu bytes\n",
	       sizeof(struct IE_NAN_ASCC_FAW));
	DBGLOG_HEX(NAN, DEBUG, buf, sizeof(struct IE_NAN_ASCC_FAW));


	if (update) {
		h = cmd;
		if (h && h->ucOui == NAN_ASCC_CMD_OUI) {
			ascc_cmd = cmd;
			localNMI = ascc_cmd->aucSrcNMIAddr;
			peerNMI = ascc_cmd->aucDestNMIAddr;

			if (isFrUsage(ascc_cmd->usage)) {
				nanAsccFrGetLocalPeerNmi(prAdapter, ascc_cmd,
							 &localNMI, &peerNMI);
			}
		}
	}

	faw = (struct IE_NAN_ASCC_FAW *)buf;

	DBGLOG(NAN, DEBUG, "Schedule category: %u (%s)\n",
	       faw->schedule_category,
	       getScheduleEntryString(faw->schedule_category));
	DBGLOG(NAN, DEBUG, "Operation: %u (%s)\n",
	       faw->operation,
	       operation_str(faw->operation));
	DBGLOG(NAN, DEBUG, "Bitmap: %08x %02x-%02x-%02x-%02x\n",
	       faw->u4Bitmap,
	       faw->byte[0], faw->byte[1], faw->byte[2], faw->byte[3]);
	DBGLOG(NAN, DEBUG, "Channel: %u\n",
	       faw->ucOpChannel);

	band = getScheduleEntryBand(faw->schedule_category);
	u4Bitmap = faw->u4Bitmap;
	category = faw->schedule_category;
	if (isAisScheduleEntry(category)) {
		struct _NAN_AIS_BITMAP *pAisSlots;
		/* Current Active AIS status */
		uint32_t u4Status;
		uint8_t ucBssIndex;
		union _NAN_BAND_CHNL_CTRL rAisChnl = {0};
		uint32_t u4SlotBitmap;
		uint32_t u4PhyTypeSet;

		if (!update)
			goto done;

		if (band >= szMaxBandNum) {
			DBGLOG(NAN, WARN, "Invalid band:%u\n", band);
			goto done;
		}
		if (!peerNMI) {
			DBGLOG(NAN, WARN, "Invalid peerNMI=%p\n",
			       peerNMI);
			goto done;
		}
		pAisSlots = prAdapter->arNanAisSlots;
		pAisSlots[band].fgCustSet = TRUE;
		pAisSlots[band].u4Bitmap = u4Bitmap;

		nanUpdateFaw(prAdapter, peerNMI, faw);

		u4Status = nanSchedGetConnChnlUsage(prAdapter, NETWORK_TYPE_AIS,
					 /* _ENUM_BAND_INDEX_T -> ENUM_BAND */
					 band + 1, &ucBssIndex,
					 &rAisChnl, &u4SlotBitmap,
					 &u4PhyTypeSet);
		if (u4Status == WLAN_STATUS_SUCCESS &&
		    ascc_cmd->scheduling_method ==
			    NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED &&
		    faw->ucOpChannel == rAisChnl.u4PrimaryChnl &&
		    u4Bitmap == 0) {
			DBGLOG(NAN, STATE, "Disconnect AP connection, ch=%u\n",
			       faw->ucOpChannel);
			aisFsmStateAbort(prAdapter,
					 DISCONNECT_REASON_CODE_LOCALLY,
					 FALSE, ucBssIndex);
		}
	} else if (isNdpScheduleEntry(category)) {
		/* Fake Attribute in nanAsccParseScheduleEntry */
		if (!update)
			goto done;

		if (!peerNMI) {
			DBGLOG(NAN, WARN, "Invalid peerNMI=%p\n",
			       peerNMI);
			goto done;
		}
		nanUpdateFaw(prAdapter, peerNMI, faw);
	} else if (isNanSocialScheduleEntry(category)) {
		/* FC */
		if (!update)
			goto done;

		if (!peerNMI) {
			DBGLOG(NAN, WARN, "Invalid peerNMI=%p\n",
			       peerNMI);
			goto done;
		}
		nanUpdateFaw(prAdapter, peerNMI, faw);
	} else {
		DBGLOG(NAN, DEBUG, "schedule entry %u not handled\n",
		       category);
	}

done:
	return sizeof(struct IE_NAN_ASCC_FAW);
}

/**
 * Table 8. USD interval field
 * 0: 256 TU
 * 1: 512 TU
 * 2: 1024 TU
 * 3: 2048 TU
 * 4: 4096 TU
 * 5: 8192 TU
 * 6~14: reserved
 * 15: Do not wake up at DW
 */
static uint32_t calculate_usd_interval(uint8_t usd_interval)
{
	if (usd_interval < 6) /* 512 * 2 ^ (n-1) */
		return (256U << usd_interval);
	else /* Not mentioned in the standard, assume Reserved */
		return 0;
}

static uint32_t nanUsdEntryHandler(struct ADAPTER *prAdapter,
				   void *cmd,
				   const uint8_t *buf,
				   u_int8_t update)
{
	struct IE_NAN_ASCC_USD *usd;
	enum _ENUM_BAND_INDEX_T band;

	DBGLOG(NAN, DEBUG, "Parsing USD schedule entry, consuming %zu bytes\n",
	       sizeof(struct IE_NAN_ASCC_USD));
	DBGLOG_HEX(NAN, DEBUG, buf, sizeof(struct IE_NAN_ASCC_USD));

	usd = (struct IE_NAN_ASCC_USD *)buf;

	DBGLOG(NAN, DEBUG, "Schedule category: %u (%s)\n",
	       usd->schedule_category,
	       getScheduleEntryString(usd->schedule_category));
	DBGLOG(NAN, DEBUG, "Operation: %u (%s)\n",
	       usd->operation,
	       operation_str(usd->operation));
	DBGLOG(NAN, DEBUG, "Bitmap: %08x %02x-%02x-%02x-%02x\n",
	       usd->u4Bitmap,
	       usd->byte[0], usd->byte[1], usd->byte[2], usd->byte[3]);
	DBGLOG(NAN, DEBUG, "Channel: %u\n", usd->ucOpChannel);
	DBGLOG(NAN, DEBUG, "USD timeout: %u\n", usd->ucUsdTimeout);
	DBGLOG(NAN, DEBUG, "Number of unsolicited SDF: %u\n",
	       usd->number_unsoliciated_sdf);
	DBGLOG(NAN, DEBUG, "USD interval: %u (%u TU)\n",
	       usd->usd_interval,
	       calculate_usd_interval(usd->usd_interval));

	band = getScheduleEntryBand(usd->schedule_category);

	if (update)
		nanUpdateUsd(prAdapter, usd);

	return sizeof(struct IE_NAN_ASCC_USD);
}

/**
 * Table 9. SD interval field
 * 0: 256 TU
 * 1: 512 TU
 * 2: 1024 TU
 * 3: 2048 TU
 * 4: 4096 TU
 * 5: 8192 TU
 * 6~14: reserved
 * 15: Do not wake up at DW
 */
static uint32_t calculate_sd_interval(uint8_t sd_interval)
{
	if (sd_interval < 6) /* 512 * 2 ^ (n-1) */
		return (256U << sd_interval);
	else /* Not mentioned in the standard, assume Reserved */
		return 0;
}

static uint32_t nanSdEntryHandler(struct ADAPTER *prAdapter,
				  void *cmd,
				  const uint8_t *buf,
				  u_int8_t update)
{
	struct IE_NAN_ASCC_SD *sd;
	enum _ENUM_BAND_INDEX_T band;

	DBGLOG(NAN, DEBUG, "Parsing SD schedule entry, consuming %zu bytes\n",
	       sizeof(struct IE_NAN_ASCC_SD));
	DBGLOG_HEX(NAN, DEBUG, buf, sizeof(struct IE_NAN_ASCC_SD));

	sd = (struct IE_NAN_ASCC_SD *)buf;

	DBGLOG(NAN, DEBUG, "Schedule category: %u (%s)\n",
	       sd->schedule_category,
	       getScheduleEntryString(sd->schedule_category));
	DBGLOG(NAN, DEBUG, "Operation: %u (%s)\n",
	       sd->operation,
	       operation_str(sd->operation));
	DBGLOG(NAN, DEBUG, "Bitmap: %08x %02x-%02x-%02x-%02x\n",
	       sd->u4Bitmap,
	       sd->byte[0], sd->byte[1], sd->byte[2], sd->byte[3]);
	DBGLOG(NAN, DEBUG, "Channel: %u\n", sd->ucOpChannel);
	DBGLOG(NAN, DEBUG, "Number of unsolicited SDF: %u\n",
	       sd->number_unsoliciated_sdf);
	DBGLOG(NAN, DEBUG, "SD interval: %u (%u TU)\n",
	       sd->sd_interval,
	       calculate_sd_interval(sd->sd_interval));
	DBGLOG(NAN, DEBUG, "SD timeout: %u\n", sd->ucSdTimeout);

	band = getScheduleEntryBand(sd->schedule_category);

	if (update)
		nanUpdateSd(prAdapter, sd);

	return sizeof(struct IE_NAN_ASCC_SD);
}

static uint32_t nanUlwEntryHandler(struct ADAPTER *prAdapter,
				   void *cmd,
				   const uint8_t *buf,
				   u_int8_t update)
{
	struct IE_NAN_ASCC_ULW *ulw;

	DBGLOG(NAN, DEBUG, "Parsing ULW schedule entry, consuming %zu bytes\n",
	       sizeof(struct IE_NAN_ASCC_ULW));
	DBGLOG_HEX(NAN, DEBUG, buf, sizeof(struct IE_NAN_ASCC_ULW));

	ulw = (struct IE_NAN_ASCC_ULW *)buf;

	DBGLOG(NAN, DEBUG, "Schedule category: %u (%s)\n",
	       ulw->schedule_category,
	       getScheduleEntryString(ulw->schedule_category));
	DBGLOG(NAN, DEBUG, "Operation: %u (%s)\n",
	       ulw->operation,
	       operation_str(ulw->operation));
	DBGLOG(NAN, DEBUG, "Starting time: %u\n",
	       ulw->u4StartingTime);
	DBGLOG(NAN, DEBUG, "Duration: %u us\n",
	       ulw->u4Duration);
	DBGLOG(NAN, DEBUG, "Period: %u us\n",
	       ulw->u4Period);
	DBGLOG(NAN, DEBUG, "Countdown: %u\n",
	       ulw->u4Countdown);
	DBGLOG(NAN, DEBUG, "Channel: %u\n",
	       ulw->ucOpChannel);

	/* TODO: set timline to exclude slots? */

	nanUpdateUlw(ulw);
	return sizeof(struct IE_NAN_ASCC_ULW);
}

static uint32_t nanDiscoveryEntryHandler(struct ADAPTER *prAdapter,
					 void *cmd,
					 const uint8_t *buf,
					 u_int8_t update)
{
	struct IE_NAN_ASCC_DISCOVERY *discovery;

	DBGLOG(NAN, DEBUG,
	       "Parsing Discovery schedule entry, consuming %zu bytes\n",
	       sizeof(struct IE_NAN_ASCC_DISCOVERY));
	DBGLOG_HEX(NAN, DEBUG, buf, sizeof(struct IE_NAN_ASCC_DISCOVERY));

	discovery = (struct IE_NAN_ASCC_DISCOVERY *)buf;

	DBGLOG(NAN, DEBUG, "Schedule category: %u (%s)\n",
	       discovery->schedule_category,
	       getScheduleEntryString(discovery->schedule_category));
	DBGLOG(NAN, DEBUG, "Operation: %u (%s)\n",
	       discovery->operation,
	       operation_str(discovery->operation));
	DBGLOG(NAN, DEBUG, "MSCP interval: %u\n",
	       discovery->ucMscpInterval);

	/* TODO: do something? */
	nanUpdateDiscovery(discovery);

	return sizeof(struct IE_NAN_ASCC_DISCOVERY);
}

static uint32_t nanGetCurrentNdpSchedule(struct ADAPTER *prAdapter,
					 uint8_t aucPeerNmi[],
					 enum ENUM_BAND eBand,
					 struct NAN_AVAIL_INFO *prAvailInfo,
					 size_t szAvailInfoNum)
{
	struct _NAN_NDL_INSTANCE_T *prNDL;
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;
	uint32_t u4SchIdx;
	uint32_t n;

	prNDL = nanDataUtilSearchNdlByMac(prAdapter, aucPeerNmi);
	if (prNDL) {
		/* Get current active timeline bitmap */
		prPeerSchRecord =
			nanSchedLookupPeerSchRecord(prAdapter, aucPeerNmi);
		u4SchIdx =
			nanSchedGetPeerSchRecordIdx(prAdapter,
						    prPeerSchRecord);
		if (u4SchIdx == NAN_INVALID_SCH_RECORD)
			return 0;

		n = nanSchedGetPeerCommonFAW(prAdapter, u4SchIdx, eBand,
					     prAvailInfo, szAvailInfoNum);
	} else {
		n = nanSchedGetLocalCommitFAW(prAdapter, eBand,
					      prAvailInfo, szAvailInfoNum);
	}
	return n;
}


/**
 * nanGetScheduleEntry() - Get schedule entries from AScC storage
 * @prAdapter: pointer to adapter
 * @u4CategoryBitmap: use the bitmap provided to collect the entries.
 *                    Can use gAsccRecord.custom_schedule_entry to use the
 *                    configured set bits.
 * @prResponse: pointer to response event as destination buffer for adding
 *		schedule entries.
 *		To get the size of required buffer without appending data,
 *		pass this pointer with NULL.
 *
 * Context:
 * Usage 1: get the required size of schedule entries with prResponse = NULL;
 * Usage 2: append the schedule entries
 *
 * Return: total size of schedule entries
 */
static uint32_t nanGetScheduleEntry(struct ADAPTER *prAdapter,
			uint32_t u4CategoryBitmap,
			/* also as flag to write to schedule entry */
			struct IE_NAN_ASCC_EVENT *prResponse)
{
	uint32_t offset = 0;
	uint32_t i;
	uint32_t j;
	enum _ENUM_BAND_INDEX_T b;
	enum ENUM_BAND eBand;
#if CFG_SUPPORT_WIFI_6G == 1
	size_t szMaxBandNum = NAN_EXT_NUM_3_BANDS;
#else
	size_t szMaxBandNum = NAN_EXT_NUM_2_BANDS;
#endif

	for (i = 0; i < ARRAY_SIZE(nanExtSchedEntry); i++) {
		if (!(u4CategoryBitmap & BIT(i)) &&
		    !isAisScheduleEntry(i))
			continue;

		b = getScheduleEntryBand(i);
		eBand = b + 1; /* _ENUM_BAND_INDEX_T -> ENUM_BAND */

		if (isAisScheduleEntry(i)) {
			union _NAN_BAND_CHNL_CTRL rChnlInfo = {0};
			uint32_t u4SlotBitmap;
			uint32_t u4PhyTypeSet;
			struct IE_NAN_ASCC_FAW *faw;

			nanSchedGetConnChnlUsage(prAdapter, NETWORK_TYPE_AIS,
						 eBand, NULL, &rChnlInfo,
						 &u4SlotBitmap, &u4PhyTypeSet);
			if (rChnlInfo.u4PrimaryChnl == 0)
				continue;

			if (unlikely(b >= szMaxBandNum)) {
				DBGLOG(NAN, WARN, "Invalid band:%u\n", b);
				continue;
			}

			DBGLOG(NAN, WARN, "Set AIS r.chnl=%u, set band=%u",
			       rChnlInfo.u4PrimaryChnl, b);
			if (prResponse) {
				faw = (struct IE_NAN_ASCC_FAW *)
						(prResponse->aucData + offset);
				faw->schedule_category = i;
				faw->operation = NAN_SCHEDULE_ENTRY_NOT_CHANGE;
				faw->u4Bitmap =
					prAdapter->arNanAisSlots[b].u4Bitmap;
				faw->ucOpChannel =
					rChnlInfo.u4PrimaryChnl;
			}
		} else if (isNdpScheduleEntry(i)) {
			struct IE_NAN_ASCC_FAW *faw;
			struct NAN_AVAIL_INFO arAvailInfo[5] = {0};
			uint32_t n;
			uint8_t *pucPeerNmi;
			uint8_t aucBcMac[] = BC_MAC_ADDR;

			/* If prResponse is NULL (size check), use BC MAC as
			 * reference for final/local schedule reporting.
			 */
			pucPeerNmi = prResponse ? prResponse->aucPeerNMIAddr :
						  aucBcMac;

			n = nanGetCurrentNdpSchedule(prAdapter,
						     pucPeerNmi,
						     eBand, arAvailInfo,
						     ARRAY_SIZE(arAvailInfo));

			for (j = 0; j < n; j++) {
				if (prResponse) {
					faw = (struct IE_NAN_ASCC_FAW *)
						(prResponse->aucData + offset);

					faw->schedule_category = i;
					faw->operation = NAN_SCHEDULE_ENTRY_ADD;
					faw->u4Bitmap =
						arAvailInfo[j].u4AvailMap;
					faw->ucOpChannel =
					     arAvailInfo[j].rChnl.u4PrimaryChnl;
				}
				offset += getScheduleEntrySize(i);
			}

			if (prResponse && n > 0)
				prResponse->u4Category |= BIT(i);

			/* might add multiple entries skip change offset */
			continue;
		} else {
			if (prResponse) {
				kalMemCopy(prResponse->aucData + offset,
					   getScheduleEntryPtr(i),
					   getScheduleEntrySize(i));
			}
		}

		if (prResponse)
			prResponse->u4Category |= BIT(i);

		offset += getScheduleEntrySize(i);
		DBGLOG(NAN, DEBUG, "Append schedule entry %u(%s), offset=%u",
		       i, getScheduleEntryString(i), offset);
	}
	DBGLOG(NAN, DEBUG, "all schedule entry size=%u\n", offset);

	return offset;
}

uint32_t nanParseScheduleEntry(struct ADAPTER *prAdapter,
			       void *cmd,
			       const uint8_t *buf, uint32_t size,
			       u_int8_t update)
{
	struct IE_NAN_ASCC_SCHEDULE *ascc_schedule;
	uint32_t offset = 0;
	uint32_t category;

	DBGLOG(NAN, DEBUG, "size=%u\n", size);
	DBGLOG_HEX(NAN, INFO, buf, size);

	while (offset < size) {
		ascc_schedule = (struct IE_NAN_ASCC_SCHEDULE *)&buf[offset];

		category = ascc_schedule->schedule_category;
		DBGLOG(NAN, DEBUG,
		       "Parsing schedule entry %u, remaining: %u\n",
		       category, size - offset);

		if (category >= ARRAY_SIZE(nanExtSchedEntry)) {
			DBGLOG(NAN, WARN, "Invalid schedule category %u\n",
			       category);
			break;

		}

		if (offset + getScheduleEntrySize(category) > size)
			break;

		if (!nanExtSchedEntry[category].handler)
			break;

		offset += nanExtSchedEntry[category].handler(prAdapter, cmd,
						buf + offset, update);
	}

	DBGLOG(NAN, DEBUG, "processed %u bytes", offset);
	return offset;
}

/**
 * Global:
 * Peer PS:
 * Calls nanExtSetFrPs()
 */
static void nanUpdateFastRecovery(struct ADAPTER *prAdapter,
				  struct IE_NAN_ASCC_CMD *cmd)
{
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord = NULL;
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc = NULL;
	struct _NAN_NDL_INSTANCE_T *prNDL = NULL;
	uint8_t aucBCAddr[] = BC_MAC_ADDR;
	uint8_t aucClusterId[MAC_ADDR_LEN] = {0};
	uint8_t *localNMI = NULL;
	uint8_t *peerNMI = NULL;
	u_int8_t fgGlobal = FALSE;
	size_t i;

	nanAsccFrGetLocalPeerNmi(prAdapter, cmd, &localNMI, &peerNMI);
	nanDevGetClusterId(prAdapter, aucClusterId);

	/* The peer NMI might be cluster ID */
	if (EQUAL_MAC_ADDR(peerNMI, aucClusterId) ||
	    EQUAL_MAC_ADDR(peerNMI, aucBCAddr)) {
		fgGlobal = TRUE;
		DBGLOG(NAN, INFO, "Apply PS to all NDL");
	} else {
		/* Get the pointer to prPeerSchRecord by NMI MAC through NDL */

		prNDL = nanDataUtilSearchNdlByMac(prAdapter, peerNMI);
		prPeerSchDesc = nanSchedSearchPeerSchDescByNmi(prAdapter,
							       peerNMI);
		prPeerSchRecord = nanSchedLookupPeerSchRecord(prAdapter,
							      peerNMI);
		if (!prNDL || !prPeerSchDesc) {
			DBGLOG(NAN, WARN, "NDL for " MACSTR " not found\n",
			       MAC2STR(peerNMI));
			return;
		}
	}

	/* Set/clear FR flags accordingly */
	if (cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
	    cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS ||
	    cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS_FR ||
	    cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS_FR) {
		if (fgGlobal) {
			for (i = 0; i < NAN_MAX_SUPPORT_NDL_NUM; i++) {

				prNDL = &prAdapter->rDataPathInfo.arNDL[i];
				if (!prNDL->fgNDLValid)
					continue;

				nanExtSetFrPs(prAdapter, prNDL, cmd, TRUE);
			}
		} else {
			nanExtSetFrPs(prAdapter, prNDL, cmd, TRUE);
		}
	} else if (cmd->usage == NAN_SCHEDULE_USAGE_FR) {
		if (fgGlobal) {
			for (i = 0; i < NAN_MAX_SUPPORT_NDL_NUM; i++) {
				prNDL = &prAdapter->rDataPathInfo.arNDL[i];
				if (!prNDL->fgNDLValid)
					continue;

				nanExtSetFrPs(prAdapter, prNDL, cmd, FALSE);
			}
		} else {
			nanExtSetFrPs(prAdapter, prNDL, cmd, FALSE);
		}
	}

	if (nanGetActivePeerNum(prAdapter) == 0)
		nanBackupTimelineMgmt(prAdapter);
	else
		nanRestoreTimelineMgmt(prAdapter);

	if (prPeerSchDesc)
		nanSchedPeerUpdateCommonFAW(prAdapter, prPeerSchDesc->u4SchIdx);
}

static enum NDP_PS_STATE
nanGetAsccPowerSavingState(struct IE_NAN_ASCC_CMD *cmd)
{
	if (!cmd)
		return NDP_PS_NONE;

	if (cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
	    cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS ||
	    cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS_FR ||
	    cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS_FR) {
		return NDP_ENTER_PS;
	} else if (cmd->usage == NAN_SCHEDULE_USAGE_FR) {
		return NDP_RESUME_FROM_PS;
	} else { /* Customized after FR, honor fgBitmapSet */
		return NDP_PS_NONE;
	}
}

static void nanUpdateGlobalCustomizedNdp(struct ADAPTER *prAdapter,
					 struct IE_NAN_ASCC_CMD *cmd)
{
	struct _NAN_SCHEDULER_T *prScheduler;
	struct _NAN_NDL_CUSTOMIZED_T *prNdlCustomized;
	uint8_t aucClusterId[MAC_ADDR_LEN] = {0};
	uint32_t r;
	uint32_t u4SchIdx;
	enum _ENUM_BAND_INDEX_T band;
	enum NAN_SCHEDULE_CATEGORY entry_idx;
	uint32_t u4BandNum = NAN_EXT_NUM_2_BANDS;
	uint32_t u4RemainAvail = 0;
	uint32_t u4BandAvail[NAN_EXT_NUM_3_BANDS] = { 0 };

	r = nanDevGetClusterId(prAdapter, aucClusterId);
	if (r != WLAN_STATUS_SUCCESS)
		return;

	if (UNEQUAL_MAC_ADDR(cmd->aucDestNMIAddr, aucClusterId))
		return;

	prScheduler = nanGetScheduler(prAdapter);
	if (!prScheduler)
		return;

	DBGLOG(NAN, DEBUG, "Update NDP by Cluster ID " MACSTR "\n",
	       MAC2STR(aucClusterId));

	prNdlCustomized = prScheduler->arGlobalCustomized;

	/* channel and bitmap saved in gAsccRecord.arNdpEntry[band][u4SchIdx]
	 * For each NDP category bitmap set,
	 * get the pointer to peer schedule entry,
	 * Set rCustomized[band].fgBitmapSet
	 * Save rCustomized[band].ucOpChannel
	 * Save rCustomized[band].u4Bitmap
	 * Call nanSchedPeerUpdateCommonFAW
	 */
	u4SchIdx = NAN_MAX_CONN_CFG;
	for (band = NAN_EXT_BAND_2G4, entry_idx = CATEGORY_NDP_FAW_2G;
	     band < ARRAY_SIZE(gAsccRecord.arNdpEntry);
	     band++, entry_idx += CATEGORY_NDP_FAW_5G -
				  CATEGORY_NDP_FAW_2G) {
		struct IE_NAN_ASCC_FAW *prSchedEntryNdp;

		if ((cmd->u4Category & BIT(entry_idx)) == 0)
			continue;

#if CFG_SUPPORT_WIFI_6G != 1
		if (band == NAN_EXT_BAND_6G)
			continue;
#endif

		prSchedEntryNdp = getScheduleEntryPtr(entry_idx);
		/* &gAsccRecord.arNdpEntry[band] */
		if (!prSchedEntryNdp)
			continue;

		nanSetCustomizedNdpBitmap(prAdapter, TRUE, 0, bandIdx[band],
					  TRUE,
					  prSchedEntryNdp[u4SchIdx].ucOpChannel,
					  prSchedEntryNdp[u4SchIdx].u4Bitmap);

		u4BandAvail[band] |= prSchedEntryNdp[u4SchIdx].u4Bitmap;
		DBGLOG(NAN, DEBUG,
		       "Set sch=%u band=%u %02x:%02x:%02x:%02x:%02x:%02x u4Bitmap=%02x-%02x-%02x-%02x ucOpChannel=%u",
		       u4SchIdx, band,
		       cmd->aucDestNMIAddr[0],
		       cmd->aucDestNMIAddr[1],
		       cmd->aucDestNMIAddr[2],
		       cmd->aucDestNMIAddr[3],
		       cmd->aucDestNMIAddr[4],
		       cmd->aucDestNMIAddr[5],
		       prSchedEntryNdp[u4SchIdx].byte[0],
		       prSchedEntryNdp[u4SchIdx].byte[1],
		       prSchedEntryNdp[u4SchIdx].byte[2],
		       prSchedEntryNdp[u4SchIdx].byte[3],
		       prSchedEntryNdp[u4SchIdx].ucOpChannel);
	}
#if (CFG_SUPPORT_NAN_6G == 1)
	u4BandNum = NAN_EXT_NUM_3_BANDS;
#endif
	for (band = NAN_EXT_BAND_2G4; band < u4BandNum; band++) {
		if (band == NAN_EXT_BAND_2G4)
			u4BandAvail[band] &= ~BIT(NAN_2G_DW_INDEX);
		if (band == NAN_EXT_BAND_5G)
			u4BandAvail[band] &= ~BIT(NAN_5G_DW_INDEX);
		u4RemainAvail |= u4BandAvail[band];
	}

	if (u4RemainAvail == 0 &&
	    (cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS ||
	     cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
	     cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS_FR ||
	     cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS_FR ||
	     cmd->usage == NAN_SCHEDULE_USAGE_GENERAL)) {
		if (!cmd->ndp_idle_timer_paused)
			cnmTimerStartTimer(prAdapter, &prScheduler->rAgingTimer,
					   60 * 1000);
	} else {
		cnmTimerStopTimer(prAdapter, &prScheduler->rAgingTimer);
	}

	if (nanGetActivePeerNum(prAdapter) == 0)
		nanBackupTimelineMgmt(prAdapter);
	else
		nanRestoreTimelineMgmt(prAdapter);

	for (u4SchIdx = 0; u4SchIdx < NAN_MAX_CONN_CFG; u4SchIdx++)
		nanSchedPeerUpdateCommonFAW(prAdapter, u4SchIdx);
}

static void nanUpdatePeerCustomizedNdp(struct ADAPTER *prAdapter,
				       struct IE_NAN_ASCC_CMD *cmd)
{
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc;
	uint32_t u4SchIdx;
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;
	struct _NAN_NDL_CUSTOMIZED_T *prNdlCustomized;
	enum _ENUM_BAND_INDEX_T band;
	enum NAN_SCHEDULE_CATEGORY entry_idx;
	uint8_t *localNMI = cmd->aucSrcNMIAddr;
	uint8_t *peerNMI = cmd->aucDestNMIAddr;
	uint32_t u4BandNum = NAN_EXT_NUM_2_BANDS;
	uint32_t u4RemainAvail = 0;
	uint32_t u4BandAvail[NAN_EXT_NUM_3_BANDS] = { 0 };

	if (isFrUsage(cmd->usage))
		nanAsccFrGetLocalPeerNmi(prAdapter, cmd, &localNMI, &peerNMI);

	prPeerSchDesc = nanSchedSearchPeerSchDescByNmi(prAdapter, peerNMI);
	if (!prPeerSchDesc) {
		DBGLOG(NAN, WARN, "PeerSchDesc for " MACSTR " not found\n",
		       MAC2STR(peerNMI));
		return;
	}

	u4SchIdx = prPeerSchDesc->u4SchIdx;
	if (unlikely(u4SchIdx >= NAN_MAX_CONN_CFG)) {
		DBGLOG(NAN, WARN, "u4SchIdx %u >= %u\n",
		       u4SchIdx, NAN_MAX_CONN_CFG);
		return;
	}

	DBGLOG(NAN, DEBUG, "Update NDP by Peer NMI " MACSTR ", SchIdx=%u\n",
	       MAC2STR(peerNMI), u4SchIdx);

	prPeerSchRecord = nanSchedGetPeerSchRecord(prAdapter, u4SchIdx);
	prNdlCustomized = prPeerSchRecord->arCustomized;

	/* channel and bitmap saved in gAsccRecord.arNdpEntry[band][u4SchIdx]
	 * For each NDP category bitmap set,
	 * get the pointer to peer schedule entry,
	 * Set rCustomized[band].fgBitmapSet
	 * Save rCustomized[band].ucOpChannel
	 * Save rCustomized[band].u4Bitmap
	 * Call nanSchedPeerUpdateCommonFAW
	 */
	for (band = NAN_EXT_BAND_2G4, entry_idx = CATEGORY_NDP_FAW_2G;
	     band < ARRAY_SIZE(gAsccRecord.arNdpEntry);
	     band++, entry_idx += CATEGORY_NDP_FAW_5G -
				  CATEGORY_NDP_FAW_2G) {
		struct IE_NAN_ASCC_FAW *prSchedEntryNdp;

		if ((cmd->u4Category & BIT(entry_idx)) == 0)
			continue;

#if CFG_SUPPORT_WIFI_6G != 1
		if (band == NAN_EXT_BAND_6G)
			continue;
#endif
		prSchedEntryNdp = getScheduleEntryPtr(entry_idx);
		/* &gAsccRecord.arNdpEntry[band] */
		if (!prSchedEntryNdp)
			continue;

		nanSetCustomizedNdpBitmap(prAdapter, FALSE,
				u4SchIdx, bandIdx[band],
				TRUE,
				prSchedEntryNdp[u4SchIdx].ucOpChannel,
				prSchedEntryNdp[u4SchIdx].u4Bitmap);

		u4BandAvail[band] |= prSchedEntryNdp[u4SchIdx].u4Bitmap;
		DBGLOG(NAN, DEBUG,
		       "Set sch=%u band=%u %02x:%02x:%02x:%02x:%02x:%02x u4Bitmap=%02x-%02x-%02x-%02x ucOpChannel=%u",
		       u4SchIdx, band,
		       peerNMI[0], peerNMI[1], peerNMI[2],
		       peerNMI[3], peerNMI[4], peerNMI[5],
		       prSchedEntryNdp[u4SchIdx].byte[0],
		       prSchedEntryNdp[u4SchIdx].byte[1],
		       prSchedEntryNdp[u4SchIdx].byte[2],
		       prSchedEntryNdp[u4SchIdx].byte[3],
		       prSchedEntryNdp[u4SchIdx].ucOpChannel);
	}
	/* Send SDF before enter power saving */
	if (cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
	    cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS)
		nanExtFrSendFollowup(prAdapter, peerNMI);

	if (nanGetActivePeerNum(prAdapter) == 0)
		nanBackupTimelineMgmt(prAdapter);
	else
		nanRestoreTimelineMgmt(prAdapter);

	nanSchedPeerUpdateCommonFAW(prAdapter, u4SchIdx);

	/* Skip calling nanSchedReleaseUnusedCommitSlot to preserve
	 * local schedule
	 */

	nanSchedCmdUpdateAvailability(prAdapter);

#if (CFG_SUPPORT_NAN_6G == 1)
	u4BandNum = NAN_EXT_NUM_3_BANDS;
#endif
	for (band = NAN_EXT_BAND_2G4; band < u4BandNum; band++) {
		if (band == NAN_EXT_BAND_2G4)
			u4BandAvail[band] &= ~BIT(NAN_2G_DW_INDEX);
		if (band == NAN_EXT_BAND_5G)
			u4BandAvail[band] &= ~BIT(NAN_5G_DW_INDEX);
		u4RemainAvail |= u4BandAvail[band];
	}

	if (u4RemainAvail == 0 &&
	    (cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS ||
	     cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
	     cmd->usage == NAN_SCHEDULE_USAGE_GENERAL ||
	     cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS_FR ||
	     cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS_FR)) {
		if (!cmd->ndp_idle_timer_paused)
			cnmTimerStartTimer(prAdapter,
					   &prPeerSchRecord->rAgingTimer,
					   60 * 1000);
	} else {
		cnmTimerStopTimer(prAdapter, &prPeerSchRecord->rAgingTimer);
	}

	/* Send SDF after resumed */
	if (cmd->usage == NAN_SCHEDULE_USAGE_FR)
		nanExtFrSendFollowup(prAdapter, peerNMI);
}

static void updatePeerNdpCustomizedSchedule(struct ADAPTER *prAdapter,
					    struct IE_NAN_ASCC_CMD *cmd)
{
	nanUpdateGlobalCustomizedNdp(prAdapter, cmd); /* dest == cluster ID */
	nanUpdatePeerCustomizedNdp(prAdapter, cmd); /* dest == peer NMI */

	/**
	 * Run the remembered reschedule events happened during PS
	 * in nanProcessASCC()
	 */
}

uint32_t nanAsccParseScheduleEntry(struct ADAPTER *prAdapter,
			       struct IE_NAN_ASCC_CMD *cmd,
			       const uint8_t *buf, uint32_t size,
			       u_int8_t update)
{
	uint32_t offset = 0;

	DBGLOG(NAN, DEBUG, "size=%u\n", size);

	offset += nanParseScheduleEntry(prAdapter, cmd,
					buf, size, update);

	if (update && isAisScheduleEntrySet(cmd->u4Category))
		nanSchedUpdateP2pAisMcc(prAdapter);

	if (update && isNdpScheduleEntrySet(cmd->u4Category))
		updatePeerNdpCustomizedSchedule(prAdapter, cmd);

	DBGLOG(NAN, DEBUG, "processed %u bytes", offset);
	return offset;
}

const char *ascc_type_str(uint8_t i)
{
	static const char * const ascc_type_string[] = {
		[0] = "Request",
		[1] = "Response",
		[2] = "Confirm",
		[3] = "Reserved",
	};

	if (likely(i < ARRAY_SIZE(ascc_type_string)))
		return ascc_type_string[i];

	return "Invalid";
}

const char *ascc_status_str(uint8_t i)
{
	/* enum NAN_ASCC_STATUS */
	static const char * const status_string[] = {
		[0] = "NAN_ASCC_STATUS_SUCCESS",
		[1] = "NAN_ASCC_STATUS_SUCCESS_BUT_CHANGED",
		[2] = "NAN_ASCC_STATUS_FAIL",
		[3] = "NAN_ASCC_STATUS_ASYNC_EVENT",
	};
	if (likely(i < ARRAY_SIZE(status_string)))
		return status_string[i];

	return "Invalid";
}

static const char *ascc_reason_str(uint8_t type, uint8_t status, uint8_t reason)
{
	/* enum NAN_ASCC_REASON */
	static const char * const reason_string_response[] = {
		[0] = "REASON_SUCCESS",
		[1] = "REASON_OVERWRITE_FAILED",
		[2] = "REASON_MODIFY_PARTLY",
		[3] = "REASON_ASCC_PS_FAILED",
		[4] = "REASON_APNAN_PS_FAILED",
		[5 ... 13] = "",
		[14] = "REASON_COMMAND_PARSING_ERROR",
		[15] = "REASON_UNDEFINED_FAILURE",
	};

	static const char * const reason_string_async[] = {
		[0] = "REASON_FIRMWARE_SCAN_STARTED",
		[1] = "REASON_FRAMEWORK_SCAN_STARTED",
		[2] = "REASON_NAN_PASSIVE_SCAN_STARTED",
		[3] = "REASON_SCHED_NEGO_COMPLETED_NDP",
		[4] = "REASON_SCHED_NEGO_COMPLETED_OTHER",
		[5] = "REASON_SCHED_CHANGED_WITHOUT_NEGO",
		[6] = "REASON_SCHED_CHANGED_LEGACY_NAN",
	};

	static const char * const reason_string_confirm[] = {
		[1] = "REASON_PEER_SUCCESS_ASCC_PS",
		[2] = "REASON_PEER_SUCCESS_APNAN_PS",
		[3] = "REASON_PEER_SUCCESS_FR_GIVEN_SCHEDULE",
		[4] = "REASON_PEER_SUCCESS_FR_DIFFERENT_SCHEDULE",
	};

	if (type == NAN_ASCC_PACKET_RESPONSE) {
		if (status != NAN_ASCC_STATUS_ASYNC_EVENT) {
			if (likely(reason < ARRAY_SIZE(reason_string_response)))
				return reason_string_response[reason] ?
				       reason_string_response[reason] :
				       "Reserved";
		} else {
			if (likely(reason < ARRAY_SIZE(reason_string_async)))
				return reason_string_async[reason] ?
				       reason_string_async[reason] :
				       "Reserved";
		}
	} else if (type == NAN_ASCC_PACKET_CONFIRM) {
		if (likely(reason < ARRAY_SIZE(reason_string_confirm)))
			return reason_string_confirm[reason] ?
			       reason_string_confirm[reason] : "Reserved";
	}

	return "Invalid";
}

const char *scheduling_method_str(uint8_t i)
{
	static const char * const sheduling_method_string[] = {
		[0] = "Forced by framework",
		[1] = "Suggested by framework and manged using SDF",
		[2] = "Suggested by framework and manged by firmware",
		[3] = "Triggered and managed by firmware (Legacy operation)",
	};

	if (likely(i < ARRAY_SIZE(sheduling_method_string)))
		return sheduling_method_string[i];

	return "Invalid";
}

static const char *usage_str(uint8_t i)
{
	static const char * const usage_string[] = {
		[0] = "General",
		[1] = "CCM",
		[2] = "Fast Connect Control",
		[3] = "Fast Recovery",
		[4] = "AP-based NAN Synchronization",
		[5] = "P2P Concurrent Discovery",
		[6] = "AScC Power-save",
		[7] = "Adaptive NAN Scheduling",
		[8] = "AP-based NAN Power-save",
		[9] = "AScC PS with FR",
		[10] = "AP-NAN PS with FR",
		[11] = "Current schedule check",
		[12] = "USD or SD schedule change",
		[13] = "NDP idle timer configuration",
		[14 ... 15] = "Reserved",
	};

	if (likely(i < ARRAY_SIZE(usage_string)))
		return usage_string[i];

	return "Invalid";
}

static const char *tx_start_time_str(uint8_t i)
{
	static const char * const tx_start_time_string[] = {
		[0] = "Start immediately",
		[1] = "After a DW",
		[2] = "After 2 DWs",
		[3 ... 7] = "Reserved",
	};

	if (likely(i < ARRAY_SIZE(tx_start_time_string)))
		return tx_start_time_string[i];

	return "Invalid";
}

static const char *band_pref_str(uint8_t i)
{
	static const char * const band_pref_string[] = {
		[0] = "2.4G",
		[1] = "5G",
		[2] = "6G",
		[3 ... 7] = "Reserved",
	};

	if (likely(i < ARRAY_SIZE(band_pref_string)))
		return band_pref_string[i];

	return "Invalid";
}

static void freePendingCmd(struct ADAPTER *prAdapter,
			   struct IE_NAN_ASCC_PENDING_CMD *prPendingCmd)
{
	DBGLOG(NAN, DEBUG, "free pending request %u\n",
	       ((struct IE_NAN_ASCC_CMD *)(prPendingCmd->cmd))->ucRequestId);

	cnmMemFree(prAdapter, prPendingCmd);
}

static uint32_t savePendingCmd(struct ADAPTER *prAdapter,
		      struct IE_NAN_ASCC_CMD *cmd)
{
	struct IE_NAN_ASCC_PENDING_CMD *prPendingCmd;

	DBGLOG(NAN, DEBUG, "req=%u method=%u usage=%u category=0x%08x\n",
	       cmd->ucRequestId, cmd->scheduling_method,
	       cmd->usage, cmd->u4Category);

	prPendingCmd = cnmMemAlloc(prAdapter, RAM_TYPE_BUF,
				   sizeof(struct IE_NAN_ASCC_PENDING_CMD) +
				   sizeof(uint8_t) * EXT_MSG_SIZE(cmd));

	if (!prPendingCmd) {
		DBGLOG(NAN, ERROR,
		       "No memory, id=%u, method=%u, usage=%u, category=0x%08x\n",
		       cmd->ucRequestId, cmd->scheduling_method,
		       cmd->usage, cmd->u4Category);
		return WLAN_STATUS_FAILURE;
	}
	kalMemZero(prPendingCmd, sizeof(struct IE_NAN_ASCC_PENDING_CMD) +
				 sizeof(uint8_t) * EXT_MSG_SIZE(cmd));

	kalMemCopy(prPendingCmd->cmd, cmd, EXT_MSG_SIZE(cmd));
	if (LINK_IS_INVALID(&g_rPendingReqList))
		LINK_INITIALIZE(&g_rPendingReqList);

	LINK_INSERT_TAIL(&g_rPendingReqList, &prPendingCmd->rLinkEntry);
	DBGLOG(NAN, TRACE,
	       "Save cmd req=%u, category=0x%08x to pending at %p, size=%zu, link num=%u\n",
	       cmd->ucRequestId, cmd->u4Category,
	       prPendingCmd->cmd, EXT_MSG_SIZE(prPendingCmd->cmd),
	       g_rPendingReqList.u4NumElem);


	return WLAN_STATUS_SUCCESS;
}

static void dumpAsccCommand(struct IE_NAN_ASCC_CMD *c)
{
	char category_buf[128] = {0};

	DBGLOG_HEX(NAN, DEBUG, c, sizeof(struct IE_NAN_ASCC_CMD));

	DBGLOG(NAN, DEBUG, "OUI: %d(%02X) (%s)\n",
	       c->ucNanOui, c->ucNanOui, oui_str(c->ucNanOui));
	DBGLOG(NAN, DEBUG, "Length: %d\n", c->u2Length);
	DBGLOG(NAN, DEBUG, "v%d.%d\n", c->ucMajorVersion, c->ucMinorVersion);
	DBGLOG(NAN, DEBUG, "ReqId: %d\n", c->ucRequestId);
	DBGLOG(NAN, DEBUG, "Type: %d (%s)\n", c->type, ascc_type_str(c->type));
	DBGLOG(NAN, DEBUG, "Scheduling method: %d (%s)\n",
	       c->scheduling_method,
	       scheduling_method_str(c->scheduling_method));
	DBGLOG(NAN, DEBUG, "Usage: %d (%s)\n", c->usage, usage_str(c->usage));
	DBGLOG(NAN, DEBUG, "SrcNMI: " MACSTR "\n", MAC2STR(c->aucSrcNMIAddr));
	DBGLOG(NAN, DEBUG, "DestNMI: " MACSTR "\n", MAC2STR(c->aucDestNMIAddr));
	DBGLOG(NAN, DEBUG, "Confirm: %d\n",
	       c->schedule_confirm_handshake_required);
	DBGLOG(NAN, DEBUG, "Start: %d (%s)\n",
	       c->data_transmission_start_timing,
	       tx_start_time_str(c->data_transmission_start_timing));
	DBGLOG(NAN, DEBUG, "Band: %u (%s)\n", c->band_preference,
	       band_pref_str(c->band_preference));
	DBGLOG(NAN, DEBUG, "Idle Timer paused: %u\n", c->ndp_idle_timer_paused);
	DBGLOG(NAN, DEBUG, "Category: 0x%08x (%s)\n", c->u4Category,
	       schedule_category_included_str(c->u4Category, category_buf,
					      sizeof(category_buf)));
}

static void dumpAsccResponse(struct IE_NAN_ASCC_EVENT *r)
{
	char category_buf[512] = {0};

	DBGLOG(NAN, DEBUG, "OUI: %d(%02X) (%s)\n",
	       r->ucNanOui, r->ucNanOui, oui_str(r->ucNanOui));
	DBGLOG(NAN, DEBUG, "Length: %d\n", r->u2Length);
	DBGLOG(NAN, DEBUG, "v%d.%d\n", r->ucMajorVersion, r->ucMinorVersion);
	DBGLOG(NAN, DEBUG, "ReqId: %d\n", r->ucRequestId);
	DBGLOG(NAN, DEBUG, "Type: %d (%s)\n",
	       r->type, ascc_type_str(r->type));
	DBGLOG(NAN, DEBUG, "Status: %d (%s)\n",
	       r->status, ascc_status_str(r->status));
	DBGLOG(NAN, DEBUG, "Reason: %d (%s)\n",
	       r->reason_code,
	       ascc_reason_str(r->type, r->status, r->reason_code));
	DBGLOG(NAN, DEBUG, "Scheduling method: %d (%s)\n",
	       r->scheduling_method,
	       scheduling_method_str(r->scheduling_method));
	DBGLOG(NAN, DEBUG, "Usage: %d (%s)\n", r->usage, usage_str(r->usage));
	DBGLOG(NAN, DEBUG, "PeerNMI: " MACSTR "\n", MAC2STR(r->aucPeerNMIAddr));
	DBGLOG(NAN, DEBUG, "Category: 0x%08x (%s)\n", r->u4Category,
	       schedule_category_included_str(r->u4Category,
					      category_buf,
					      sizeof(category_buf)));
}

static void dumpAsccEvent(struct IE_NAN_ASCC_EVENT *e)
{
	char category_buf[512] = {0};

	DBGLOG(NAN, DEBUG, "OUI: %d(%02X) (%s)\n",
	       e->ucNanOui, e->ucNanOui, oui_str(e->ucNanOui));
	DBGLOG(NAN, DEBUG, "Length: %d\n", e->u2Length);
	DBGLOG(NAN, DEBUG, "v%d.%d\n", e->ucMajorVersion, e->ucMinorVersion);
	DBGLOG(NAN, DEBUG, "ReqId: %d\n", e->ucRequestId);
	DBGLOG(NAN, DEBUG, "Type: %d (%s)\n",
	       e->type, ascc_type_str(e->type));
	DBGLOG(NAN, DEBUG, "Status: %d (%s)\n",
	       e->status, ascc_status_str(e->status));
	DBGLOG(NAN, DEBUG, "Reason: %d (%s)\n",
	       e->reason_code,
	       ascc_reason_str(e->type, e->status, e->reason_code));
	DBGLOG(NAN, DEBUG, "Scheduling method: %d (%s)\n",
	       e->scheduling_method,
	       scheduling_method_str(e->scheduling_method));
	DBGLOG(NAN, DEBUG, "Usage: %d (%s)\n", e->usage, usage_str(e->usage));
	DBGLOG(NAN, DEBUG, "PeerNMI: " MACSTR "\n", MAC2STR(e->aucPeerNMIAddr));
	DBGLOG(NAN, DEBUG, "Category: 0x%08x (%s)\n", e->u4Category,
	       schedule_category_included_str(e->u4Category,
					      category_buf,
					      sizeof(category_buf)));
}

static void dumpAsccScheduleEntry(void *prScheduleEntry, size_t szSize)
{
	uint32_t offset = 0;
	struct IE_NAN_ASCC_SCHEDULE *ascc_schedule;
	uint32_t category;

	DBGLOG_HEX(NAN, INFO, prScheduleEntry, szSize);

	while (offset < szSize) {
		ascc_schedule =
			(struct IE_NAN_ASCC_SCHEDULE *)&prScheduleEntry[offset];

		category = ascc_schedule->schedule_category;
		DBGLOG(NAN, DEBUG,
		       "Parsing schedule entry %u, remaining: %u\n",
		       category, szSize - offset);

		if (category >= ARRAY_SIZE(nanExtSchedEntry)) {
			DBGLOG(NAN, WARN, "Invalid schedule category %u\n",
			       category);
			break;

		}

		DBGLOG(NAN, DEBUG, "Schedule entry: %s\n",
		       getScheduleEntryString(category));

		DBGLOG_HEX(NAN, DEBUG, ascc_schedule,
			   getScheduleEntrySize(category));

		if (offset + getScheduleEntrySize(category) > szSize)
			break;

		offset += getScheduleEntrySize(category);
	}
}

/* Logic implement according to Table 14 in V2.0
 * Schedule entries for Status 01 (success but changed) or 11 (asyn event)
 * For each adopted (modified) schedule, schedule entry shall be provided.
 * For asynchronous reason code 3, 4, 5, and 6, schedule entry shall be provided
 */
static u_int8_t nanAsccResponseNeedScheduleEntry(enum NAN_ASCC_STATUS status,
						 enum NAN_ASCC_REASON reason)
{
	return status == NAN_ASCC_STATUS_SUCCESS_BUT_CHANGED ||
		(status == NAN_ASCC_STATUS_ASYNC_EVENT &&
		 (reason == NAN_ASCC_REASON_SCHED_NEGO_COMPLETED_NDP ||
		  reason == NAN_ASCC_REASON_SCHED_NEGO_COMPLETED_OTHER ||
		  reason == NAN_ASCC_REASON_SCHED_CHANGED_WITHOUT_NEGO ||
		  reason == NAN_ASCC_REASON_SCHED_CHANGED_LEGACY_NAN));
}

/* Implement according to Table 14, 15 in V2.0 and
 * Reason 0: FW triggered scan started
 * Reason 1: Framework triggered scan started
 * Reason 2: Wi-Fi Aware Passive scan started
 */
u_int8_t nanAsccResponseNeedAsyncEvent(enum NAN_ASCC_STATUS status,
					enum NAN_ASCC_REASON reason)
{
	return (status == NAN_ASCC_STATUS_ASYNC_EVENT &&
		(reason == NAN_ASCC_REASON_SCHED_NEGO_COMPLETED_NDP ||
		 reason == NAN_ASCC_REASON_SCHED_NEGO_COMPLETED_OTHER ||
		 reason == NAN_ASCC_REASON_SCHED_CHANGED_WITHOUT_NEGO ||
		 reason == NAN_ASCC_REASON_SCHED_CHANGED_LEGACY_NAN));
}

/**
 * nanCopyPendingScheduleEntry() - Copy schedule entry from pending command
 * @prAdapter: pointer to adapter
 * @prResponse: pointer to response event as destination buffer for schedule
 *		entries
 * @prCmd: pointer to pending AScC command to access source buffer for schedule
 *		  entries
 *
 * Context: limited to the usage when the schedule entry to be replied is
 * identical to the ones stored in request command
 *
 * Return: size of copied size
 */
static uint32_t nanCopyPendingScheduleEntry(struct ADAPTER *prAdapter,
			struct IE_NAN_ASCC_EVENT *prResponse,
			struct IE_NAN_ASCC_CMD *prCmd)
{
	kalMemCopy(prResponse->aucData, prCmd->aucEntry,
		   ASCC_CMD_BODY_SIZE(prCmd));

	return ASCC_CMD_BODY_SIZE(prCmd);
}

/**
 * Compose AScC asynchrnouns event
 * TODO: just a draft, need to refine
 */
static uint32_t nanAddAsccAsyncEvent(struct ADAPTER *prAdapter,
				     struct NAN_ASCC_ASYNC_EVENT *prAsync,
				     enum NAN_ASCC_REASON reason)
{
	prAsync->ucEvent = reason;
	DBGLOG(NAN, DEBUG, "Set AsyncEvent: %u\n",
	       prAsync->ucEvent);

	return sizeof(struct NAN_ASCC_ASYNC_EVENT);
}

static uint32_t nanParseAsyncEvent(struct ADAPTER *prAdapter,
				   struct NAN_ASCC_ASYNC_EVENT *prAsync)
{
	DBGLOG(NAN, DEBUG, "AsyncEvent: %u\n",
	       prAsync->ucEvent);

	return 0;
}

/**
 * Compose AScC Response message
 */
static uint32_t nanComposeASCCResponse(struct ADAPTER *prAdapter,
				struct IE_NAN_ASCC_CMD *cmd,
				enum NAN_ASCC_PACKET_TYPE type,
				enum NAN_ASCC_STATUS status,
				enum NAN_ASCC_REASON reason)
{
	struct IE_NAN_ASCC_EVENT *prResponse;
	uint32_t entry_size = 0;
	uint32_t u4ScheduleEntrySize = 0;
	uint32_t u4AsyncEventSize = 0;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;

	DBGLOG(NAN, DEBUG, "request=%u usage=%u, type=%u status=%u reason=%u\n",
	       cmd->ucRequestId, cmd->usage, type, status, reason);

	/* determine required schedule entry size */
	if (cmd->usage == NAN_SCHEDULE_USAGE_CHECK_SCHEDULE) {
		uint8_t aucBcMac[] = BC_MAC_ADDR;
		uint32_t u4TmpCategory = gAsccRecord.custom_schedule_entry |
					 cmd->u4Category;

		if (EQUAL_MAC_ADDR(cmd->aucDestNMIAddr, aucBcMac))
			u4TmpCategory |= NDP_ENTRY_BITMAP;

		/* collect all ever set schedule entries */
		u4ScheduleEntrySize = nanGetScheduleEntry(prAdapter,
					u4TmpCategory,
					NULL);
	} else if (cmd->usage == NAN_SCHEDULE_USAGE_FR) {
		DBGLOG(NAN, DEBUG, "Need to generate schedule entry for FR\n");
		/* copy the schedule entries from command */
	} else if (nanAsccResponseNeedScheduleEntry(status, reason) ||
		   cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
		   cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS ||
		   cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS_FR ||
		   cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS_FR) {
		DBGLOG(NAN, DEBUG,
		       "Need schedule entry (usage=%u, status=%u, reason=%u)\n",
		       cmd->usage, status, reason);
		/* copy the schedule entries from command */
		u4ScheduleEntrySize = ASCC_CMD_BODY_SIZE(cmd);
	}

	/* determine required async event size */
	if (nanAsccResponseNeedAsyncEvent(status, reason)) {
		DBGLOG(NAN, DEBUG, "Need async event\n");
		u4AsyncEventSize = sizeof(struct NAN_ASCC_ASYNC_EVENT);
	}

	/* Get a buffer to fill response */
	prResponse = cnmMemAlloc(prAdapter, RAM_TYPE_BUF,
				 NAN_MAX_EXT_DATA_SIZE);
	if (!prResponse) {
		rStatus = WLAN_STATUS_FAILURE;
		goto done;
	}

	prResponse->ucNanOui = NAN_ASCC_CMD_OUI;
	prResponse->u2Length =
		sizeof(struct IE_NAN_ASCC_EVENT) - ASCC_EVENT_HDR_LEN +
		u4ScheduleEntrySize + u4AsyncEventSize;
	DBGLOG(NAN, TRACE, "u2Length = %u (%zu-%lu+%u+%u)\n",
	       prResponse->u2Length,
	       sizeof(struct IE_NAN_ASCC_EVENT), ASCC_EVENT_HDR_LEN,
	       u4ScheduleEntrySize, u4AsyncEventSize);
	/* Larger than allocated buffer size */
	if (EXT_MSG_SIZE(prResponse) > NAN_MAX_EXT_DATA_SIZE) {
		rStatus = WLAN_STATUS_FAILURE;
		goto done;
	}

	prResponse->ucMajorVersion = 2;
	prResponse->ucMinorVersion = 1;

	prResponse->ucRequestId = cmd->ucRequestId;
	prResponse->type = type;
	prResponse->status = status;
	prResponse->reason_code = reason;
	prResponse->scheduling_method = cmd->scheduling_method;
	prResponse->usage = cmd->usage;
	COPY_MAC_ADDR(prResponse->aucPeerNMIAddr, cmd->aucDestNMIAddr);
	prResponse->u4Category = cmd->u4Category;

	if (cmd->usage == NAN_SCHEDULE_USAGE_CHECK_SCHEDULE) {
		uint8_t aucBcMac[] = BC_MAC_ADDR;
		uint32_t u4TmpCategory = gAsccRecord.custom_schedule_entry |
					 cmd->u4Category;

		if (EQUAL_MAC_ADDR(cmd->aucDestNMIAddr, aucBcMac))
			u4TmpCategory |= NDP_ENTRY_BITMAP;

		u4ScheduleEntrySize = nanGetScheduleEntry(prAdapter,
				    u4TmpCategory,
				    prResponse);
		/* Update length with actual size */
		prResponse->u2Length = sizeof(struct IE_NAN_ASCC_EVENT) -
				       ASCC_EVENT_HDR_LEN +
				       u4ScheduleEntrySize + u4AsyncEventSize;
	} else if (cmd->usage == NAN_SCHEDULE_USAGE_FR) {
		/* FR command does not set schedule entry, copy to reply */
		struct IE_NAN_ASCC_DW *prDw;

		prResponse->u4Category = 0;
		prResponse->u2Length += sizeof(struct IE_NAN_ASCC_DW) * 2;

		prDw = (struct IE_NAN_ASCC_DW *)prResponse->aucData;
		*prDw = (struct IE_NAN_ASCC_DW){
		       .schedule_category = CATEGORY_DW_2G,
		       .operation = NAN_SCHEDULE_ENTRY_ADD,
		       .start_offset = 0,
		       .ucOpChannel = g_r2gDwChnl.u4PrimaryChnl,
		       .dw_wakeup_interval = 1, /* 512TU */
		       .discovery_beacon_enabled = 1,
		       };
		prResponse->u4Category |= BIT(prDw->schedule_category);

		prDw++;
		*prDw = (struct IE_NAN_ASCC_DW){
		       .schedule_category = CATEGORY_DW_5G,
		       .operation = NAN_SCHEDULE_ENTRY_ADD,
		       .start_offset = 8,
		       .ucOpChannel = g_r5gDwChnl.u4PrimaryChnl,
		       .dw_wakeup_interval = 1, /* 512TU */
		       .discovery_beacon_enabled = 1,
		       };
		prResponse->u4Category |= BIT(prDw->schedule_category);
	} else if (nanAsccResponseNeedScheduleEntry(status, reason) ||
		   cmd->usage == NAN_SCHEDULE_USAGE_ASCC_PS ||
		   cmd->usage == NAN_SCHEDULE_USAGE_APNAN_PS) {
		nanCopyPendingScheduleEntry(prAdapter, prResponse, cmd);
	} else { /* no schedule entries replied */
		prResponse->u4Category = 0;
	}

	if (nanAsccResponseNeedAsyncEvent(status, reason))
		nanAddAsccAsyncEvent(prAdapter,
				(struct NAN_ASCC_ASYNC_EVENT *)
				&prResponse->aucData[u4ScheduleEntrySize],
				reason);

	/* log to verify the result */
	dumpAsccResponse(prResponse);

	if (prResponse->u4Category) {
		entry_size = nanParseScheduleEntry(prAdapter,
					NULL,
					prResponse->aucData,
					ASCC_EVENT_BODY_SIZE(prResponse),
					FALSE);
	}

	if (nanAsccResponseNeedAsyncEvent(prResponse->status,
					  prResponse->reason_code))
		nanParseAsyncEvent(prAdapter, (struct NAN_ASCC_ASYNC_EVENT *)
				      &prResponse->aucData[entry_size]);

	/* Reuse the buffer from passed in from HAL */
	DBGLOG(NAN, DEBUG, "Copy %zu bytes\n", EXT_MSG_SIZE(prResponse));
	kalMemCopy(cmd, prResponse, EXT_MSG_SIZE(prResponse));

	if (cmd->usage == NAN_SCHEDULE_USAGE_FR) {
		if (EXT_MSG_SIZE(prResponse) > sizeof(aucFrConfirm))
			DBGLOG(NAN, WARN,
			       "FR confirm message too large, %u > %zu",
			       EXT_MSG_SIZE(prResponse), sizeof(aucFrConfirm));
		else
			kalMemCopy(aucFrConfirm, prResponse,
				   EXT_MSG_SIZE(prResponse));
	}

done:
	if (prResponse)
		cnmMemFree(prAdapter, prResponse);

	return rStatus;
}

static uint32_t nanAsccResponse(struct ADAPTER *prAdapter,
				struct IE_NAN_ASCC_CMD *cmd,
				enum NAN_ASCC_STATUS status,
				enum NAN_ASCC_REASON reason)
{
	enum NAN_ASCC_PACKET_TYPE type = NAN_ASCC_PACKET_RESPONSE;

	if (cmd->usage == NAN_SCHEDULE_USAGE_CHECK_SCHEDULE) { /* case 7 */
		type = NAN_ASCC_PACKET_RESPONSE;
		status = NAN_ASCC_STATUS_SUCCESS;
		reason = NAN_ASCC_REASON_SUCCESS;
	}

	return nanComposeASCCResponse(prAdapter, cmd, type, status, reason);
}

/* Handle on any social timeline changed of add, modify, delete */
void nanExtReconfigureCustFaw(struct ADAPTER *prAdapter)
{
	enum _ENUM_BAND_INDEX_T band;
	enum NAN_SCHEDULE_CATEGORY entry_idx;
	uint32_t custom_schedule_entry =
		gAsccRecord.custom_schedule_entry & SOCIAL_ENTRY_BITMAP;
	struct IE_NAN_ASCC_FAW *faw;
	struct IE_NAN_ASCC_USD *usd;
	struct IE_NAN_ASCC_SD *sd;

	nanSchedNegoCustFawRemoveEntry(prAdapter, pcCustomFawTag);

	/* FC */
	for (band = NAN_EXT_BAND_2G4, entry_idx = CATEGORY_FC_2G;
	     band < ARRAY_SIZE(gAsccRecord.arFcEntry);
	     band++, entry_idx += CATEGORY_FC_5G - CATEGORY_FC_2G) {
		if ((custom_schedule_entry & BIT(entry_idx)) == 0)
			continue;

		faw = &gAsccRecord.arFcEntry[band];
		nanSchedNegoCustFawAddEntry(prAdapter,
					    &(struct _NAN_CUST_FAW_ENTRY){
					    .pcTag = pcCustomFawTag,
					    .ucOpChannel = faw->ucOpChannel,
					    .eBand = bandTable[band],
					    .u4Bitmap = faw->u4Bitmap});
	}

	/* USD */
	for (band = NAN_EXT_BAND_2G4, entry_idx = CATEGORY_USD_2G;
	     band < ARRAY_SIZE(gAsccRecord.arUsdEntry);
	     band++, entry_idx += CATEGORY_USD_5G - CATEGORY_USD_2G) {
		if ((custom_schedule_entry & BIT(entry_idx)) == 0)
			continue;

		usd = &gAsccRecord.arUsdEntry[band];
		nanSchedNegoCustFawAddEntry(prAdapter,
					    &(struct _NAN_CUST_FAW_ENTRY){
					    .pcTag = pcCustomFawTag,
					    .ucOpChannel = usd->ucOpChannel,
					    .eBand = bandTable[band],
					    .u4Bitmap = usd->u4Bitmap});
	}

	/* SD */
	for (band = NAN_EXT_BAND_2G4, entry_idx = CATEGORY_SD_2G;
	     band < ARRAY_SIZE(gAsccRecord.arSdEntry);
	     band++, entry_idx += CATEGORY_SD_5G - CATEGORY_SD_2G) {
		if ((custom_schedule_entry & BIT(entry_idx)) == 0)
			continue;

		sd = &gAsccRecord.arSdEntry[band];
		nanSchedNegoCustFawAddEntry(prAdapter,
					    &(struct _NAN_CUST_FAW_ENTRY){
					    .pcTag = pcCustomFawTag,
					    .ucOpChannel = sd->ucOpChannel,
					    .eBand = bandTable[band],
					    .u4Bitmap = sd->u4Bitmap});
	}

	nanSchedNegoCustFawReconfigure(prAdapter);
}

/**
 * nanProcessAsccCommand() - Process ASCC command from framework
 * @prAdapter: pointer to adapter
 * @buf: buffer holding command and to be filled with response message
 * @u4Size: buffer size of passsed-in buf
 *
 * Context:
 *   The response shall be filled back into the buf in binary format
 *   to be replied to framework,
 *   The binary array will be translated to hexadecimal string in
 *   nanExtParseCmd().
 *   The u4Size shall be checked when filling the response message.
 *
 * Return:
 * WLAN_STATUS_SUCCESS on success;
 * WLAN_STATUS_FAILURE on fail;
 * WLAN_STATUS_PENDING to wait for event from firmware and run OID complete
 */

uint32_t nanProcessAsccCommand(struct ADAPTER *prAdapter, const uint8_t *buf,
			       size_t u4Size)
{
	uint32_t r = WLAN_STATUS_SUCCESS;
	uint32_t offset = 0;
	struct IE_NAN_ASCC_CMD *c = (struct IE_NAN_ASCC_CMD *)buf;
	u_int8_t fgUpdate;
	uint8_t i;
	void *prScheduleEntry;

	DBGLOG(NAN, DEBUG, "Consuming %zu bytes\n",
	       sizeof(struct IE_NAN_ASCC_CMD));

	dumpAsccCommand(c);

	if (g_ucNanIsOn) {
		/* In case the bitmap is set but no schedule entry appended,
		 * clear each schedule entry if the associated schedule category
		 * bitmap is set.
		 * The new schedule entry value will be copied to the record in
		 * nanAsccParseScheduleEntry().
		 */
		for (i = 0; i < sizeof(c->u4Category) * CHAR_BIT; i++) {
			if ((c->u4Category & BIT(i)) == 0)
				continue;

			prScheduleEntry = getScheduleEntryPtr(i);
			kalMemZero(prScheduleEntry, getScheduleEntrySize(i));
		}

		fgUpdate = c->usage != NAN_SCHEDULE_USAGE_CHECK_SCHEDULE;

		offset += OFFSET_OF(struct IE_NAN_ASCC_CMD, aucEntry);
		offset += nanAsccParseScheduleEntry(prAdapter, c, c->aucEntry,
						    ASCC_CMD_BODY_SIZE(c),
						    fgUpdate);

		DBGLOG(NAN, DEBUG, "parsed, custom_schedule_entry=0x%08x\n",
		       gAsccRecord.custom_schedule_entry);

		DBGLOG(NAN, DEBUG, "Proceed to send command\n");
		if (c->usage != NAN_SCHEDULE_USAGE_CHECK_SCHEDULE) {
			/* pass whole command to sync settings */
			nanSchedUpdateCustomCommands(prAdapter, buf,
						     ASCC_CMD_SIZE(buf));
		}

		/* update timeline */
		if (isNanSocialScheduleEntrySet(c->u4Category) && g_ucNanIsOn)
			nanExtReconfigureCustFaw(prAdapter);

	} else { /* used later for sending response */
		DBGLOG(NAN, DEBUG, "Save command to pending list\n");
		r = savePendingCmd(prAdapter, c);
		if (r != WLAN_STATUS_SUCCESS)
			return WLAN_STATUS_FAILURE;
	}

	return r;
}

static void nanAsccProcessAllPendingCommands(struct ADAPTER *prAdapter)
{
	struct LINK_ENTRY *prEntry;
	struct LINK_ENTRY *prNextEntry;
	struct IE_NAN_ASCC_PENDING_CMD *prPendingCmd;

	if (LINK_IS_INVALID(&g_rPendingReqList))
		return;

	LINK_FOR_EACH_SAFE(prEntry, prNextEntry, &g_rPendingReqList) {
		prPendingCmd = LINK_ENTRY(prEntry,
					  struct IE_NAN_ASCC_PENDING_CMD,
					  rLinkEntry);
		LINK_REMOVE_KNOWN_ENTRY(&g_rPendingReqList, prEntry);

		DBGLOG(NAN, DEBUG, "link num=%u\n",
		       g_rPendingReqList.u4NumElem);

		DBGLOG(NAN, TRACE, "Process cmd at %p, size=%zu\n",
		       prPendingCmd->cmd, EXT_MSG_SIZE(prPendingCmd->cmd));
		nanProcessAsccCommand(prAdapter, prPendingCmd->cmd,
				      EXT_MSG_SIZE(prPendingCmd->cmd));
		freePendingCmd(prAdapter, prPendingCmd);
	}
}

static void nanAsccSetFastConnect(struct ADAPTER *prAdapter, u_int8_t fgEnable,
				  const char *pcReason)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);
	uint8_t *buf;
	/* Allocate sufficient size, but might pass to nanProcessAsccCommand()
	 * with shorter length.
	 *					5G=Y	5G=N
	 * 1. enable=1, mode=2: 2G + 5G		2G+5G	2G
	 * 2. enable=1, mode=1: 5G		5G	None
	 * 3. enable=0				None	None
	 */
	size_t szSize = sizeof(struct IE_NAN_ASCC_CMD) +
			sizeof(struct IE_NAN_ASCC_FAW) * 2;
	struct IE_NAN_ASCC_CMD *cmd;
	struct IE_NAN_ASCC_FAW *prFc2G = NULL;
	struct IE_NAN_ASCC_FAW *prFc5G = NULL;
	uint32_t u4Bitmap;
	size_t u4CmdSize;
	size_t offset = 0; /* offset of aucEntry[] for placing schedule entry */
	union _NAN_BAND_CHNL_CTRL rP2p5gChnlInfo;
	union _NAN_BAND_CHNL_CTRL rP2p2gChnlInfo;
	struct IE_NAN_ASCC_FAW *prCurrFc2G;
	struct IE_NAN_ASCC_FAW *prCurrFc5G;
	struct IE_NAN_ASCC_DW *prCurrDw2G;
	struct IE_NAN_ASCC_DW *prCurrDw5G;

	if (!prAdapter->rWifiVar.fgNanAutoFC)
		return;

	if (!g_ucNanIsOn)
		return;

	/* Already in disabled state */
	if (!fgEnable &&
	    !isNanFcScheduleEntrySet(gAsccRecord.custom_schedule_entry))
		return;

	prCurrFc2G = getScheduleEntryPtr(CATEGORY_FC_2G);
	prCurrFc5G = getScheduleEntryPtr(CATEGORY_FC_5G);

	/* If P2P concurrent, do not set FC */
	rP2p5gChnlInfo = nanGetActiveChnl(prAdapter, NETWORK_TYPE_P2P, BAND_5G);
	rP2p2gChnlInfo = nanGetActiveChnl(prAdapter, NETWORK_TYPE_P2P,
					  BAND_2G4);
	if (fgEnable) {
		prCurrDw2G = getScheduleEntryPtr(CATEGORY_DW_2G);
		prCurrDw5G = getScheduleEntryPtr(CATEGORY_DW_5G);

		if (prAdapter->rWifiVar.fgNanAutoFC >= 1 &&
		    rP2p5gChnlInfo.u4PrimaryChnl ||
		    prAdapter->rWifiVar.fgNanAutoFC == 2 &&
		    rP2p2gChnlInfo.u4PrimaryChnl) {
			DBGLOG(NAN, DEBUG,
			       "Skip (%s) enable FC mode %u since P2P is connected at %u/%u\n",
			       pcReason, prAdapter->rWifiVar.fgNanAutoFC,
			       rP2p5gChnlInfo.u4PrimaryChnl,
			       rP2p2gChnlInfo.u4PrimaryChnl);
			return;
		}

		if (prCurrDw2G->dw_wakeup_interval > 1 ||
		    prCurrDw5G->dw_wakeup_interval > 1) {
			DBGLOG(NAN, DEBUG,
			       "Skip (%s) enable FC mode %u since in PS mode DW=%u/%u\n",
			       pcReason, prAdapter->rWifiVar.fgNanAutoFC,
			       prCurrDw2G->dw_wakeup_interval,
			       prCurrDw5G->dw_wakeup_interval);
			return;
		}
	}

	if (fgEnable && prScheduler->fgFollowPeerUlw) {
		DBGLOG(NAN, DEBUG,
		       "Skip (%s) enable FC mode %u since following peer's ULW",
		       pcReason, prAdapter->rWifiVar.fgNanAutoFC);
		return;
	}

	DBGLOG(NAN, DEBUG, "(%s) FC mode=%u set %u, P2P is connected at %u/%u",
	       pcReason, prAdapter->rWifiVar.fgNanAutoFC, fgEnable,
	       rP2p5gChnlInfo.u4PrimaryChnl, rP2p2gChnlInfo.u4PrimaryChnl);

	buf = cnmMemAlloc(prAdapter, RAM_TYPE_BUF, szSize);
	if (!buf)
		return;

	kalMemZero(buf, szSize);

	cmd = (struct IE_NAN_ASCC_CMD *)buf;

	*cmd = (struct IE_NAN_ASCC_CMD) {
		.ucNanOui = NAN_ASCC_CMD_OUI,
		.u2Length = sizeof(struct IE_NAN_ASCC_CMD) - ASCC_CMD_HDR_LEN,
		.ucMajorVersion = 2,
		.ucMinorVersion = 1,
		.ucRequestId = 0,
		.type = NAN_ASCC_PACKET_REQUEST,
		.scheduling_method = NAN_SCHEDULE_METHOD_FW_MANAGED,
		.usage = NAN_SCHEDULE_USAGE_FC,
	};

	if (prAdapter->rWifiVar.fgNanAutoFC == 2) { /* 2G + 5G */
		prFc2G = (struct IE_NAN_ASCC_FAW *)&cmd->aucEntry[offset];

		if (fgEnable)
			u4Bitmap = 0x00030002;  /* #67 */ /* #68: 0x000f000e */
		else
			u4Bitmap = 0x00000000;

		*prFc2G = (struct IE_NAN_ASCC_FAW) {
			.schedule_category = CATEGORY_FC_2G,
			.operation = NAN_SCHEDULE_ENTRY_ADD,
			.u4Bitmap = u4Bitmap,
			.ucOpChannel = g_r2gDwChnl.u4PrimaryChnl,
		};
		cmd->u4Category |= BIT(prFc2G->schedule_category);
		cmd->u2Length += sizeof(struct IE_NAN_ASCC_FAW);

		offset += sizeof(struct IE_NAN_ASCC_FAW);
	}


	if (prScheduler && (prScheduler->fgEn5gL || prScheduler->fgEn5gH)) {
		prFc5G = (struct IE_NAN_ASCC_FAW *)&cmd->aucEntry[offset];

		if (fgEnable)
			u4Bitmap = 0x00000e00;  /* #69 */ /* #70: 0x03003e00 */
		else
			u4Bitmap = 0x00000000;

		*prFc5G = (struct IE_NAN_ASCC_FAW) {
			.schedule_category = CATEGORY_FC_5G,
			.operation = NAN_SCHEDULE_ENTRY_ADD,
			.u4Bitmap = u4Bitmap,
			.ucOpChannel = g_r5gDwChnl.u4PrimaryChnl,
		};
		cmd->u4Category |= BIT(prFc5G->schedule_category);
		cmd->u2Length += sizeof(struct IE_NAN_ASCC_FAW);

		offset += sizeof(struct IE_NAN_ASCC_FAW);
	}

	if ((prFc2G == NULL &&
	     prCurrFc2G->u4Bitmap == 0 && prCurrFc2G->ucOpChannel == 0 ||
	     prFc2G && prFc2G->u4Bitmap == prCurrFc2G->u4Bitmap &&
		       prFc2G->ucOpChannel == prCurrFc2G->ucOpChannel) &&
	    (prFc5G == NULL &&
	     prCurrFc5G->u4Bitmap == 0 && prCurrFc5G->ucOpChannel == 0 ||
	     prFc5G && prFc5G->u4Bitmap == prCurrFc5G->u4Bitmap &&
		       prFc5G->ucOpChannel == prCurrFc5G->ucOpChannel)) {
		DBGLOG(NAN, INFO, "Skip (%s) setting same FC arguments",
		       pcReason);
		goto done;
	}

	u4CmdSize = sizeof(struct IE_NAN_ASCC_CMD) + offset;
	nanProcessAsccCommand(prAdapter, buf, u4CmdSize);

done:
	cnmMemFree(prAdapter, buf);
}

/**
 * The AScC command entry point
 *
 * Usage:
 * Enter PS, if (active_peer==0) set DW > 1, disable FC
 *	NAN_SCHEDULE_USAGE_ASCC_PS (TC 5.* with long DW, TC2.* with DW=1)
 *	NAN_SCHEDULE_USAGE_APNAN_PS (TC 6.* with long DW, combined with ASC)
 *	NAN_SCHEDULE_USAGE_ASCC_PS_FR (TC7.* with long DW)
 *	NAN_SCHEDULE_USAGE_APNAN_PS_FR (TC7.* with long DW)
 *	NAN_SCHEDULE_USAGE_GENERAL (TC 2.* with DW=1)
 *
 * Exit PS, set DW=1, enable FC
 *	NAN_SCHEDULE_USAGE_FR (TC7.* with DW=1)
 *
 * Customize bitmap:
 *	NAN_SCHEDULE_USAGE_GENERAL (TC 3.*)
 *
 * NAN_SCHEDULE_USAGE_FC
 * NAN_SCHEDULE_USAGE_APNAN
 */
uint32_t nanProcessASCC(struct ADAPTER *prAdapter, const uint8_t *buf,
			size_t u4Size)
{
	uint32_t r = WLAN_STATUS_SUCCESS;
	enum NAN_ASCC_STATUS status = NAN_ASCC_STATUS_SUCCESS;
	enum NAN_ASCC_REASON reason = NAN_ASCC_REASON_SUCCESS;
	struct IE_NAN_ASCC_CMD *c = (struct IE_NAN_ASCC_CMD *)buf;
	struct _NAN_SCHEDULER_T *prNanScheduler = nanGetScheduler(prAdapter);
	struct IE_NAN_ASCC_DW *pDw2G;
	struct IE_NAN_ASCC_DW *pDw5G;
	uint32_t u4Category;
	uint8_t b4Usage;

	r = nanProcessAsccCommand(prAdapter, buf, u4Size);
	if (r != WLAN_STATUS_SUCCESS)
		return WLAN_STATUS_FAILURE;

	/* backup the value in the command */
	b4Usage = c->usage;
	u4Category = c->u4Category;
	/* FR command might carry only DW but no NDP schedule entry
	 * Call nanExtSetFrPs() to set prPeerSchRecord->fgInPowerSaving or
	 */
	if (isFrUsage(b4Usage))
		nanUpdateFastRecovery(prAdapter, c);

	r = nanAsccResponse(prAdapter, (struct IE_NAN_ASCC_CMD *)buf,
			    status, reason);
	/* NOTE: nanAsccResponse() reuses buf to fill IE_NAN_ASCC_EVENT,
	 * the fields in command cannot be accessed as expected now.
	 * If following code depends on fields in command, need to
	 * backup the value like b4Usage.
	 */
	if (isFrUsage(b4Usage) ||
	    b4Usage == NAN_SCHEDULE_USAGE_CHECK_SCHEDULE) {
		/**
		 * the new Fast Recovery device is successfully resigtered
		 * if a peer matched cmd->aucDestNMIAddr && in FR PS
		 * TODO: NAN_SCHEDULE_USAGE_CHECK_SCHEDULE matching peerNMI
		 */
		nanIndicateActiveFrResponse(prAdapter,
					    c->ucRequestId,
					    NAN_FR_PACKET_RESPONSE,
					    NAN_FR_RESPONSE_SUCCESS);
	}

	pDw2G = getScheduleEntryPtr(CATEGORY_DW_2G);
	pDw5G = getScheduleEntryPtr(CATEGORY_DW_5G);

	DBGLOG(NAN, INFO, "Usage=%u(%s), ActivePeer=%u, 2G DW=%u, 5G DW=%u",
	       b4Usage, usage_str(b4Usage), nanGetActivePeerNum(prAdapter),
	       pDw2G->dw_wakeup_interval,
	       pDw5G->dw_wakeup_interval);

	switch (b4Usage) {
	/* set DW, Enter/exit PS */
	case NAN_SCHEDULE_USAGE_ASCC_PS:
	/* Same as ASCC_PS when AP connected, change role in FW */
	case NAN_SCHEDULE_USAGE_APNAN_PS:

	/* Enter PS: set DW, Enter PS (TC7 FR enter PS) */
	case NAN_SCHEDULE_USAGE_ASCC_PS_FR:
	case NAN_SCHEDULE_USAGE_APNAN_PS_FR:

	/* Enter PS: Scan sets DW=1 and restore. Exit PS: APNAN_PS */
	case NAN_SCHEDULE_USAGE_GENERAL:

		if (nanGetPowerSavingPeerNum(prAdapter) > 0)
			prNanScheduler->ucPowerSavingDwInterval =
				kal_min_t(uint32_t, pDw2G->dw_wakeup_interval,
						    pDw5G->dw_wakeup_interval);

		/* DW interval > 512ms, stop FC, else switch on FC */
		if (nanGetActivePeerNum(prAdapter) == 0 &&
		    ((pDw2G->dw_wakeup_interval > 1 ||
		      pDw5G->dw_wakeup_interval > 1) ||
		     /* PS sets long DW to be restored by scan */
		     nanAsccGetBackupCustomizedDw(prAdapter) > 1)) {

			nanAsccSetBackupCustomizedDw(prAdapter,
				     kal_min_t(uint32_t,
					       pDw2G->dw_wakeup_interval,
					       pDw5G->dw_wakeup_interval));

			/* Scan sets DW with usage=GENERAL,
			 * Don't let scan control DW customize FC implicitly
			 */
			if (!isNanFcScheduleEntrySet(u4Category) &&
			    b4Usage != NAN_SCHEDULE_USAGE_GENERAL)
				nanAsccSetFastConnect(prAdapter, FALSE,
						      "Enter PS");

			/* Enter AP-NAN PS, RELEASE customize AIS channels */
			if (b4Usage == NAN_SCHEDULE_USAGE_APNAN_PS)
				nanSetConcurrentCustomFAW(prAdapter, FALSE);

			nanSchedReleaseUnusedCommitSlot(prAdapter);
		} else {
			/* Don't let scan control DW customize FC implicitly */
			if (!isNanFcScheduleEntrySet(u4Category) &&
			    b4Usage != NAN_SCHEDULE_USAGE_GENERAL)
				nanAsccSetFastConnect(prAdapter, TRUE,
						      "Exit PS");

			nanSetConcurrentCustomFAW(prAdapter, TRUE);
		}

		/* TODO: nanSchedCmdUpdateAvailability(prAdapter); */

		if (isPsUsage(b4Usage))
			nanExtCheckSchedule(prAdapter);

		break;

	/* Exit PS: (TC7 FR exit PS) */
	case NAN_SCHEDULE_USAGE_FR:
		if (nanGetActivePeerNum(prAdapter) > 0) {
			uint8_t ucBackupDw;

			ucBackupDw = nanAsccGetBackupCustomizedDw(prAdapter);

			/* Avoid scan done set it back to long DW */
			if (ucBackupDw != 1)
				nanAsccSetBackupCustomizedDw(prAdapter, 1);
			nanAsccSetCustomizedDw(prAdapter, 1, "FR");
			if (!isNanFcScheduleEntrySet(u4Category))
				nanAsccSetFastConnect(prAdapter, TRUE, "FR");
		}

		if (nanGetPowerSavingPeerNum(prAdapter) == 0)
			prNanScheduler->ucPowerSavingDwInterval = 1;

		if (prNanScheduler &&
		    prNanScheduler->eRescheduleEventInPS != RESCHEDULE_NULL)
			nanRescheduleNdlIfNeeded(prAdapter,
					prNanScheduler->eRescheduleEventInPS,
					prNanScheduler->prRescheduleNdlInPS);
		break;

	case NAN_SCHEDULE_USAGE_FC:
		break;

	case NAN_SCHEDULE_USAGE_CCM:
	case NAN_SCHEDULE_USAGE_APNAN:
	case NAN_SCHEDULE_USAGE_P2P_DISCOVERY:
	case NAN_SCHEDULE_USAGE_ANS:
	case NAN_SCHEDULE_USAGE_CHECK_SCHEDULE:
	case NAN_SCHEDULE_USAGE_SD_USD:
	case NAN_SCHEDULE_USAGE_NDP_IDLE_TIMER:
	default:
		break;
	}

	return r;
}

void nanSetFlashCommunication(struct ADAPTER *prAdapter, u_int8_t fgEnable,
			      const char *pcReason)
{
	nanAsccSetFastConnect(prAdapter, fgEnable, pcReason);
}

void nanAsccNanOnHandler(struct ADAPTER *prAdapter)
{
	nanSchedNegoCustFawRemoveEntry(prAdapter, pcCustomFawTag);
	nanSetFlashCommunication(prAdapter, TRUE, "NAN on");
	nanAsccProcessAllPendingCommands(prAdapter);
}

static void nanAsccResetSettings(struct ADAPTER *prAdapter)
{
	kalMemZero(&gAsccRecord, sizeof(gAsccRecord));
}

static void nanAsccClearPendingCommands(struct ADAPTER *prAdapter)
{
	struct LINK_ENTRY *prEntry;
	struct LINK_ENTRY *prNextEntry;
	struct IE_NAN_ASCC_PENDING_CMD *prPendingCmd;

	if (LINK_IS_INVALID(&g_rPendingReqList))
		return;

	LINK_FOR_EACH_SAFE(prEntry, prNextEntry, &g_rPendingReqList) {
		prPendingCmd = LINK_ENTRY(prEntry,
					  struct IE_NAN_ASCC_PENDING_CMD,
					  rLinkEntry);
		LINK_REMOVE_KNOWN_ENTRY(&g_rPendingReqList, prEntry);
		DBGLOG(NAN, TRACE, "Free cmd at %p, size=%zu\n",
		       prPendingCmd->cmd, EXT_MSG_SIZE(prPendingCmd->cmd));
		freePendingCmd(prAdapter, prPendingCmd);
	}
}

void nanAsccStopTimers(struct ADAPTER *prAdapter)
{
	nanAsccStopUsdTimer(prAdapter);
	nanAsccStopSdTimer(prAdapter);
}

static void nanAsccReset(struct ADAPTER *prAdapter)
{
	nanAsccStopTimers(prAdapter);
	nanAsccResetSettings(prAdapter);
	nanAsccClearPendingCommands(prAdapter);
}

void nanAsccNanOffHandler(struct ADAPTER *prAdapter)
{
	nanAsccReset(prAdapter);
}

uint32_t nanGetFcSlots(struct ADAPTER *prAdapter)
{
	enum _ENUM_BAND_INDEX_T band;
	enum NAN_SCHEDULE_CATEGORY entry_idx;
	struct IE_NAN_ASCC_FAW *faw;
	uint32_t custom_schedule_entry =
		gAsccRecord.custom_schedule_entry & SOCIAL_ENTRY_BITMAP;
	uint32_t u4Bitmap = 0;

	for (band = NAN_EXT_BAND_2G4, entry_idx = CATEGORY_FC_2G;
	     band < ARRAY_SIZE(gAsccRecord.arFcEntry);
	     band++, entry_idx += CATEGORY_FC_5G - CATEGORY_FC_2G) {
		if ((custom_schedule_entry & BIT(entry_idx)) == 0)
			continue;

		faw = &gAsccRecord.arFcEntry[band];
		u4Bitmap |= faw->u4Bitmap;
	}

	DBGLOG(NAN, TEMP, "FC slots: %02x-%02x-%02x-%02x\n",
	       ((uint8_t *)&u4Bitmap)[0], ((uint8_t *)&u4Bitmap)[1],
	       ((uint8_t *)&u4Bitmap)[2], ((uint8_t *)&u4Bitmap)[3]);
	return u4Bitmap;
}

uint32_t nanGetTimelineFcSlots(struct ADAPTER *prAdapter, size_t szTimelineIdx,
			       size_t szSlotIdx)
{
	enum _ENUM_BAND_INDEX_T band;
	enum NAN_SCHEDULE_CATEGORY entry_idx;
	struct IE_NAN_ASCC_FAW *faw;
	uint32_t custom_schedule_entry =
		gAsccRecord.custom_schedule_entry & SOCIAL_ENTRY_BITMAP;
	uint32_t u4Bitmap = 0;
	size_t szLimit;

	if (NAN_IS_5G_TIMELINE(prAdapter, szTimelineIdx)) {
		band = NAN_EXT_BAND_5G;
		entry_idx = CATEGORY_FC_5G;
		szLimit = ARRAY_SIZE(gAsccRecord.arFcEntry);
	} else {
		band = NAN_EXT_BAND_2G4;
		entry_idx = CATEGORY_FC_2G;
		szLimit = NAN_EXT_BAND_5G;
	}

	for ( ; band < szLimit;
	     band++, entry_idx += CATEGORY_FC_5G - CATEGORY_FC_2G) {
		if ((custom_schedule_entry & BIT(entry_idx)) == 0)
			continue;

		faw = &gAsccRecord.arFcEntry[band];
		u4Bitmap |= faw->u4Bitmap;
	}

	NAN_DW_DBGLOG(NAN, DEBUG, TRUE, szSlotIdx,
		      "Timeline %u FC slots: %02x-%02x-%02x-%02x\n",
		      szTimelineIdx,
		      ((uint8_t *)&u4Bitmap)[0], ((uint8_t *)&u4Bitmap)[1],
		      ((uint8_t *)&u4Bitmap)[2], ((uint8_t *)&u4Bitmap)[3]);

	return u4Bitmap;
}

/*
 * @szSlotIdx: slot index [0..512) representing the range in 0~8192 TU
 */
u_int8_t nanIsChnlSwitchSlot(struct ADAPTER *prAdapter,
			     unsigned char fgPrintLog,
			     size_t szTimeLineIdx,
			     size_t szSlotIdx)
{
#if (CFG_SUPPORT_NAN_11BE == 1)
/* Use 7,10,11,30,31 for channel switch */
#define NAN_SLOT_MASK_TYPE_M2_CH_SWITCH 0xC0000C80
/* Use 7,11 for channel switch */
#define NAN_SLOT_MASK_TYPE_M4_CH_SWITCH 0x00000880

#define NAN_SLOT_IS_M2_CH_SWITCH(_szSlotIdx) \
	(BIT(NAN_SLOT_INDEX(_szSlotIdx)) & NAN_SLOT_MASK_TYPE_M2_CH_SWITCH)
#define NAN_SLOT_IS_M4_CH_SWITCH(_szSlotIdx)\
	(BIT(NAN_SLOT_INDEX(_szSlotIdx)) & NAN_SLOT_MASK_TYPE_M4_CH_SWITCH)

	if (prAdapter->rWifiVar.ucNanEhtCHSwitchMode == 2 &&
	    NAN_SLOT_IS_M2_CH_SWITCH(szSlotIdx)) {
		NAN_DW_DBGLOG(NAN, DEBUG, fgPrintLog, szSlotIdx,
			      "Tidx(%zu) CH switch slot(%zu): Force empty for M2 CH switch\n",
			      szTimeLineIdx, szSlotIdx);
		return TRUE;
	}

	if (prAdapter->rWifiVar.ucNanEhtCHSwitchMode == 4 &&
	    NAN_SLOT_IS_M4_CH_SWITCH(szSlotIdx)) {
		NAN_DW_DBGLOG(NAN, DEBUG, fgPrintLog, szSlotIdx,
			      "Tidx(%zu) CH switch slot(%zu): Force empty for M4 CH switch\n",
			      szTimeLineIdx, szSlotIdx);
		return TRUE;
	}

#undef NAN_SLOT_MASK_TYPE_M2_CH_SWITCH
#undef NAN_SLOT_MASK_TYPE_M4_CH_SWITCH
#undef NAN_SLOT_IS_M2_CH_SWITCH
#undef NAN_SLOT_IS_M4_CH_SWITCH
#endif
	NAN_DW_DBGLOG(NAN, TEMP, fgPrintLog, szSlotIdx,
		      "Tidx(%zu) CH switch slot(%zu): not channel switch\n",
		      szTimeLineIdx, szSlotIdx);
	return FALSE;
}

/* currently not used */
struct IE_NAN_ASCC_PENDING_CMD *getPendingCommand(uint8_t ucRequestId)
{
	struct LINK_ENTRY *prEntry;
	struct IE_NAN_ASCC_PENDING_CMD *prPendingCmd;
	struct IE_NAN_ASCC_CMD *cmd;

	LINK_FOR_EACH(prEntry, &g_rPendingReqList) {
		prPendingCmd = LINK_ENTRY(prEntry,
					  struct IE_NAN_ASCC_PENDING_CMD,
					  rLinkEntry);
		cmd = (struct IE_NAN_ASCC_CMD *)prPendingCmd->cmd;
		if (cmd->ucRequestId == ucRequestId) {
			LINK_REMOVE_KNOWN_ENTRY(&g_rPendingReqList, prEntry);
			break;
		}
	}

	if (!prPendingCmd || cmd->ucRequestId != ucRequestId) {
		DBGLOG(NAN, DEBUG,
		       "No pending request %u found\n", ucRequestId);
		return NULL;
	}

	DBGLOG(NAN, DEBUG,
	       "link num=%u, cmd->u4Category=0x%08x\n",
	       g_rPendingReqList.u4NumElem, cmd->u4Category);

	return prPendingCmd;
}

static void nanAsccResetNdlBitmap(struct ADAPTER *prAdapter,
				  uint32_t schedule_category)
{
	uint32_t u4SchIdx;
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;
	enum _ENUM_BAND_INDEX_T band;
#if CFG_SUPPORT_WIFI_6G == 1
	size_t szMaxBandNum = NAN_EXT_NUM_3_BANDS;
#else
	size_t szMaxBandNum = NAN_EXT_NUM_2_BANDS;
#endif

	band = getScheduleEntryBand(schedule_category);
	if (band >= szMaxBandNum) {
		DBGLOG(NAN, WARN, "Invalid band:%u\n", band);
		return;
	}

	for (u4SchIdx = 0; u4SchIdx < NAN_MAX_CONN_CFG; u4SchIdx++) {
		prPeerSchRecord = nanSchedGetPeerSchRecord(prAdapter, u4SchIdx);
		if (!prPeerSchRecord->fgActive)
			continue;

		if (prPeerSchRecord->arCustomized[band].fgBitmapSet) {
			kalMemZero(&prPeerSchRecord->arCustomized[band],
				   sizeof(struct _NAN_NDL_CUSTOMIZED_T));
			nanSchedPeerUpdateCommonFAW(prAdapter, u4SchIdx);
		}
	}
}

/* u4SchIdx: prPeerSchDesc->u4SchIdx */
void nanExtClearCustomNdpFaw(uint32_t u4SchIdx)
{
	enum _ENUM_BAND_INDEX_T band;
	enum NAN_SCHEDULE_CATEGORY entry_idx;
	struct IE_NAN_ASCC_FAW *prSchedEntryNdp;

	if ((gAsccRecord.u4NdpEntryConnSetBitmap & BIT(u4SchIdx)) == 0)
		return;

	for (band = NAN_EXT_BAND_2G4, entry_idx = CATEGORY_NDP_FAW_2G;
	     band < ARRAY_SIZE(gAsccRecord.arNdpEntry);
	     band++, entry_idx += CATEGORY_NDP_FAW_5G -
				  CATEGORY_NDP_FAW_2G) {
		prSchedEntryNdp = getScheduleEntryPtr(entry_idx);
		if (!prSchedEntryNdp)
			continue;

		kalMemZero(&prSchedEntryNdp[u4SchIdx],
			   sizeof(prSchedEntryNdp[u4SchIdx]));
	}

	gAsccRecord.u4NdpEntryConnSetBitmap &= ~BIT(u4SchIdx);

	if (gAsccRecord.u4NdpEntryConnSetBitmap == 0)
		gAsccRecord.custom_schedule_entry &= ~NDP_ENTRY_BITMAP;
}

/* ucDwInterval map to dw_wakeup_interval:
 *	ucDwInterval=1:  512TU,  dw_wakeup_interval = 1
 *	ucDwInterval=2:  1024TU, dw_wakeup_interval = 2
 *	ucDwInterval=4:  2048TU, dw_wakeup_interval = 3
 *	ucDwInterval=8:  4096TU, dw_wakeup_interval = 4
 *	ucDwInterval=16: 8192TU, dw_wakeup_interval = 5
 */
static size_t set_dw_interval(struct IE_NAN_ASCC_DW *prDw,
			      uint8_t ucCategory, uint8_t ucDwInterval)
{
	uint8_t ucOpChannel = g_r2gDwChnl.u4PrimaryChnl;
	uint8_t ucStartOffset = 0;
	uint8_t n;

	if (ucCategory == CATEGORY_DW_2G) {
		ucOpChannel = g_r2gDwChnl.u4PrimaryChnl;
		ucStartOffset = 0; /* in unit of 16 TU */
	} else if (ucCategory == CATEGORY_DW_5G) {
		ucOpChannel = g_r5gDwChnl.u4PrimaryChnl;
		ucStartOffset = 8; /* in unit of 16 TU */
	} else {
		return 0;
	}

	kalMemZero(prDw, sizeof(*prDw));

	prDw->schedule_category = ucCategory;
	prDw->ucOpChannel = ucOpChannel;
	prDw->start_offset = ucStartOffset;
	prDw->operation = NAN_SCHEDULE_ENTRY_ADD;
	prDw->discovery_beacon_enabled = 0;

	/* 1: 512 TU (1 DW)
	 * 2: 1024 TU (2 DW)
	 * 3: 2048 TU (4 DW)
	 * 4: 4096 TU (8 DW)
	 * 5: 8192 TU (16 DW)
	 */
	for (n = 5; n > 0; n--) {
		if (BIT(n - 1) == ucDwInterval)
			break;
	}
	prDw->dw_wakeup_interval = n;

	return sizeof(*prDw);
}

static size_t set_faw_bitmap(struct ADAPTER *prAdapter,
			     struct IE_NAN_ASCC_FAW *prFc, uint8_t ucCategory,
			     uint32_t u4FcBitmap, uint8_t ucOpChannel)
{
	prFc->schedule_category = ucCategory;
	prFc->ucOpChannel = ucOpChannel;
	prFc->operation = NAN_SCHEDULE_ENTRY_ADD;
	prFc->u4Bitmap = u4FcBitmap;

	return sizeof(*prFc);
}

/**
 * cmd_3-2 DW interval change
 * cmd_3-3 Current Schedule Check
 * cmd_3-4 Fast Connect removal
 * cmd_3-5 Full NDP disable
 * cmd_3-6 Half NDP enable
 * cmd_3-7 AP connection and renegotiation
 * cmd_3-8 Remove schedule: AP
 * cmd_3-9 Overwrite schedule: Higher NDP and lower AP
 */
int nan_ext_set_powersave(struct ADAPTER *prAdapter,
			  char *pcCommand, int32_t i4TotalLen)
{
	const size_t sz5gTimeLineIdx = nanGetTimelineMgmtIndexByBand(prAdapter,
								     BAND_5G);
	uint32_t u4BufLen;
	struct NanExtCmdMsg extCmd = {0};
	uint8_t aucOwnMac[MAC_ADDR_LEN] = {0};
	uint8_t aucPeerMac[MAC_ADDR_LEN] = {0};
	uint32_t u4Idx;
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRec;
	/* mtk_cfg80211_vendor_nan_ext */
	struct IE_NAN_ASCC_CMD *c = (struct IE_NAN_ASCC_CMD *)extCmd.data;
	struct IE_NAN_ASCC_DW *prDw;
	size_t offset = 0;

	/* Get local NMI */
	nanGetLocalNmi(prAdapter, aucOwnMac);


	if (kalStrStr(pcCommand, "PurePs") || kalStrStr(pcCommand, "ApNanPs"))
		return nan_ext_set_fr_powersave(prAdapter,
						pcCommand, i4TotalLen);

	/* AsccPsDw */

	/* Get peer NMI */
	for (u4Idx = 0; u4Idx < NAN_MAX_CONN_CFG; u4Idx++) {
		prPeerSchRec = nanSchedGetPeerSchRecord(prAdapter, u4Idx);

		if (prPeerSchRec && prPeerSchRec->fgActive) {
			COPY_MAC_ADDR(aucPeerMac, prPeerSchRec->aucNmiAddr);
			break;
		}
	}

	c->ucNanOui = NAN_ASCC_CMD_OUI;
	c->u2Length = sizeof(struct IE_NAN_ASCC_CMD) - ASCC_CMD_HDR_LEN;
	c->ucMajorVersion = 2;
	c->ucMinorVersion = 2;
	c->ucRequestId = 1;

	c->type = NAN_ASCC_PACKET_REQUEST;
	c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_SUGGESTED_FW;

	COPY_MAC_ADDR(c->aucSrcNMIAddr, aucOwnMac);
	nanDevGetClusterId(prAdapter, c->aucDestNMIAddr);
	c->data_transmission_start_timing = 0;
	c->band_preference = NAN_SCHEDULE_BAND_PREF_2G;

	if (kalStrStr(pcCommand, "AsccPsDw")) { /* 4DW, 8DW, 16DW */
		const char *prefix = "AsccPsDw";
		const char *pos = kalStrStr(pcCommand, prefix);
		int n = 0; /* parsed number will be stored here */

		if (pos) {
			const char *p;

			p = pos + (sizeof("AsccPsDw") - 1);
			if (*p >= '0' && *p <= '9') {
				/* Accumulate digits into n: n = n*10 + digit */
				while (*p >= '0' && *p <= '9') {
					n = n * 10 + (*p - '0');
					p++;
				}
			}
		}


		DBGLOG(NAN, DEBUG, "Set DW %u", n);

		c->usage = NAN_SCHEDULE_USAGE_ASCC_PS;
		c->u4Category = 0;

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_interval(prDw, CATEGORY_DW_2G, n);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_interval(prDw, CATEGORY_DW_5G, n);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);
	} else if (kalStrStr(pcCommand, "Ascc3-2")) { /* 16 DW interval */
		c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
		c->usage = NAN_SCHEDULE_USAGE_GENERAL;
		c->u4Category = 0;

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_interval(prDw, CATEGORY_DW_2G, 16);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_interval(prDw, CATEGORY_DW_5G, 16);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);
	} else if (kalStrStr(pcCommand, "Ascc3-3")) { /* check schedule */
		c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
		c->usage = NAN_SCHEDULE_USAGE_CHECK_SCHEDULE;
		COPY_MAC_ADDR(c->aucDestNMIAddr, aucPeerMac);
		c->u4Category = BIT(CATEGORY_NDP_FAW_2G) |
				BIT(CATEGORY_NDP_FAW_5G) |
				BIT(CATEGORY_NDP_FAW_6G);
	} else if (kalStrStr(pcCommand, "Ascc3-4")) { /* FC removal */
		struct IE_NAN_ASCC_FAW *prFc;

		c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
		c->usage = NAN_SCHEDULE_USAGE_GENERAL;
		c->u4Category = 0;

		prFc = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFc, CATEGORY_FC_2G,
					 0x00000000, g_r2gDwChnl.u4PrimaryChnl);
		c->u4Category |= BIT(prFc->schedule_category);
		c->u2Length += sizeof(*prFc);

		prFc = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFc, CATEGORY_FC_5G,
					 0x00000000, g_r5gDwChnl.u4PrimaryChnl);
		c->u4Category |= BIT(prFc->schedule_category);
		c->u2Length += sizeof(*prFc);
	} else if (kalStrStr(pcCommand, "Ascc3-5")) { /* Full NDP disable */
		struct IE_NAN_ASCC_FAW *prFc;

		/* NOTE: user might set c->ndp_idle_timer_paused = TRUE here */
		c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
		c->usage = NAN_SCHEDULE_USAGE_GENERAL;
		COPY_MAC_ADDR(c->aucDestNMIAddr, aucPeerMac);
		c->u4Category = 0;

		prFc = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFc, CATEGORY_NDP_FAW_2G,
					 0x00000000, 0xFF); /* Disable all */
		c->u4Category |= BIT(prFc->schedule_category);
		c->u2Length += sizeof(*prFc);

		prFc = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFc, CATEGORY_NDP_FAW_5G,
					 0x00000000, 0xFF); /* Disable all */
		c->u4Category |= BIT(prFc->schedule_category);
		c->u2Length += sizeof(*prFc);

#if (CFG_SUPPORT_NAN_6G == 1)
		prFc = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFc, CATEGORY_NDP_FAW_6G,
					 0x00000000, 0xFF); /* Disable all */
		c->u4Category |= BIT(prFc->schedule_category);
		c->u2Length += sizeof(*prFc);
#endif
	} else if (kalStrStr(pcCommand, "Ascc3-6")) { /* Half NDP enable  */
		struct IE_NAN_ASCC_FAW *prFaw;

		c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
		c->usage = NAN_SCHEDULE_USAGE_GENERAL;
		COPY_MAC_ADDR(c->aucDestNMIAddr, aucPeerMac);
		c->u4Category = 0;

		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_NDP_FAW_2G,
					 0x00000000, 0xFF); /* Disable all */
		c->u4Category |= BIT(prFaw->schedule_category);
		c->u2Length += sizeof(*prFaw);

#if (CFG_SUPPORT_NAN_6G == 1)
		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_NDP_FAW_5G,
					 0x00000F00, 0xFF); /* follow current */
		c->u4Category |= BIT(prFaw->schedule_category);
		c->u2Length += sizeof(*prFaw);

		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_NDP_FAW_6G,
					 0xFF00F000, 0xFF); /* follow current */
		c->u4Category |= BIT(prFaw->schedule_category);
		c->u2Length += sizeof(*prFaw);
#else
		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_NDP_FAW_5G,
					 0xFF00FF00, 0xFF); /* follow current */
		c->u4Category |= BIT(prFaw->schedule_category);
		c->u2Length += sizeof(*prFaw);
#endif
	} else if (kalStrStr(pcCommand, "Ascc3-7")) {
		/* AP conn reschedule */
		DBGLOG(NAN, DEBUG,
		       "Perform 3.5 and 3.6 then connect one device to AP chn 36 or 40");
		return 0;
	} else if (kalStrStr(pcCommand, "Ascc3-8")) { /* Remove AP schedule */
		struct IE_NAN_ASCC_FAW *prFaw;
		union _NAN_BAND_CHNL_CTRL rAisChnlInfo = {0};
		uint32_t u4SlotBitmap;
		uint32_t u4PhyTypeSet;
		uint8_t ucBssIndex;
		struct BSS_INFO *prBssInfo;

		nanSchedGetConnChnlUsageByTimeline(prAdapter, NETWORK_TYPE_AIS,
						 sz5gTimeLineIdx, &rAisChnlInfo,
						 &u4SlotBitmap, &u4PhyTypeSet);

		c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
		c->usage = NAN_SCHEDULE_USAGE_GENERAL;
		c->band_preference = NAN_SCHEDULE_BAND_PREF_5G;

		nanSchedGetConnChnlUsage(prAdapter, NETWORK_TYPE_AIS,
					  BAND_5G, NULL, &rAisChnlInfo,
					  &u4SlotBitmap, &u4PhyTypeSet);

		for (ucBssIndex = 0; ucBssIndex < MAX_BSSID_NUM; ucBssIndex++) {
			prBssInfo = aisGetAisBssInfo(prAdapter, ucBssIndex);
			if (prBssInfo &&
			    prBssInfo->eNetworkType != NETWORK_TYPE_AIS)
				break;
		}
		if (prBssInfo)
			COPY_MAC_ADDR(c->aucDestNMIAddr, prBssInfo->aucBSSID);
		c->u4Category = 0;

		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		prFaw->ucOpChannel = rAisChnlInfo.u4PrimaryChnl;
		c->u4Category |= BIT(prFaw->schedule_category);
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_AP_5G,
					 0x00000000,
					 rAisChnlInfo.u4PrimaryChnl);
		c->u2Length += sizeof(*prFaw);
	} else if (kalStrStr(pcCommand, "Ascc3-9")) { /* Higher NDP Lower AP */
		struct IE_NAN_ASCC_FAW *prFaw;
		union _NAN_BAND_CHNL_CTRL rAisChnlInfo = {0};
		uint32_t u4SlotBitmap;
		uint32_t u4PhyTypeSet;

		nanSchedGetConnChnlUsageByTimeline(prAdapter, NETWORK_TYPE_AIS,
						 sz5gTimeLineIdx, &rAisChnlInfo,
						 &u4SlotBitmap, &u4PhyTypeSet);

		c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_FORCED;
		c->usage = NAN_SCHEDULE_USAGE_GENERAL;
		c->band_preference = NAN_SCHEDULE_BAND_PREF_5G;
		c->u4Category = 0;

		nanSchedGetConnChnlUsage(prAdapter, NETWORK_TYPE_AIS,
					  BAND_5G, NULL, &rAisChnlInfo,
					  &u4SlotBitmap, &u4PhyTypeSet);

#if (CFG_SUPPORT_NAN_6G == 1)
		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_NDP_FAW_6G,
					 0xFFF0FFF0, 0xFF); /* Higher NDP */
		c->u4Category |= BIT(prFaw->schedule_category);
		c->u2Length += sizeof(*prFaw);
#endif

		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_NDP_FAW_5G,
					 0xFFF0FFF0, 0xFF); /* Higher NDP */
		c->u4Category |= BIT(prFaw->schedule_category);
		c->u2Length += sizeof(*prFaw);

		prFaw = (struct IE_NAN_ASCC_FAW *)&c->aucEntry[offset];
		prFaw->ucOpChannel = rAisChnlInfo.u4PrimaryChnl;
		offset += set_faw_bitmap(prAdapter, prFaw, CATEGORY_AP_5G,
					 0x000F000F, /* Lower AP */
					 rAisChnlInfo.u4PrimaryChnl);
		c->u4Category |= BIT(prFaw->schedule_category);
		c->u2Length += sizeof(*prFaw);
	} else if (kalStrStr(pcCommand, "Ascc7-1")) { /* Enter PS (FR) */

		c->scheduling_method =
			NAN_SCHEDULE_METHOD_FRAMEWORK_SUGGESTED_FW;
		c->usage = NAN_SCHEDULE_USAGE_ASCC_PS_FR;
		c->band_preference = NAN_SCHEDULE_BAND_PREF_2G;

		COPY_MAC_ADDR(c->aucDestNMIAddr, aucPeerMac);
		c->schedule_confirm_handshake_required = 1;
		c->ndp_idle_timer_paused = TRUE;
		c->u4Category = 0;

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_interval(prDw, CATEGORY_DW_2G, 16);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_interval(prDw, CATEGORY_DW_5G, 16);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);
	} else if (kalStrStr(pcCommand, "Ascc7-2")) { /* Exit PS (FR) */
		c->scheduling_method =
			NAN_SCHEDULE_METHOD_FRAMEWORK_SUGGESTED_FW;
		c->usage = NAN_SCHEDULE_USAGE_FR;
		c->band_preference = NAN_SCHEDULE_BAND_PREF_2G;

		COPY_MAC_ADDR(c->aucDestNMIAddr, aucPeerMac);
		c->schedule_confirm_handshake_required = 1;
		c->ndp_idle_timer_paused = FALSE;
		c->u4Category = 0;
	}

	extCmd.fwHeader.msgLen = ASCC_CMD_SIZE(c);

	kalIoctl(prAdapter->prGlueInfo, wlanoidNANExtCmd,
			    &extCmd, sizeof(extCmd), &u4BufLen);
	return 0;
}

/* Return:
 * 1: 512TU
 * 2: 1024TU
 * 4: 2048TU
 * 8: 4096TU
 * 16: 8192TU
 */
uint8_t nanAsccGetCustomizedDw(struct ADAPTER *prAdapter)
{
	struct IE_NAN_ASCC_DW *prDw = NULL;
	uint8_t n = 1;

	if (gAsccRecord.custom_schedule_entry & BIT(CATEGORY_DW_5G))
		prDw = getScheduleEntryPtr(CATEGORY_DW_5G);
	else if (gAsccRecord.custom_schedule_entry & BIT(CATEGORY_DW_2G))
		prDw = getScheduleEntryPtr(CATEGORY_DW_2G);

	if (prDw)
		n = get_dw_interval(prDw);

	DBGLOG(NAN, DEBUG, "Get customized DW=%u", n);
	return n;
}

/* ucDwInterval:
 * 1: 512TU
 * 2: 1024TU
 * 4: 2048TU
 * 8: 4096
 * 16: 8192TU
 */
void nanAsccSetCustomizedDw(struct ADAPTER *prAdapter, uint8_t ucDwInterval,
			    const char *pcReason)
{
	struct IE_NAN_ASCC_CMD *prCmd;
	struct IE_NAN_ASCC_DW *prDw; /* 4 bytes */
	size_t offset = 0;
	uint8_t aucResetDwCmd[sizeof(*prCmd) + sizeof(*prDw) * 2] = {0};

	prCmd = (struct IE_NAN_ASCC_CMD *)aucResetDwCmd;

	prCmd->ucNanOui = NAN_ASCC_CMD_OUI;
	prCmd->u2Length = sizeof(struct IE_NAN_ASCC_CMD) - ASCC_CMD_HDR_LEN;

	prCmd->ucMajorVersion = 2;
	prCmd->ucMinorVersion = 1;
	prCmd->ucRequestId = 1;

	prCmd->type = NAN_ASCC_PACKET_REQUEST;
	prCmd->scheduling_method = NAN_SCHEDULE_METHOD_FW_MANAGED;
	prCmd->usage = NAN_SCHEDULE_USAGE_GENERAL;

	prCmd->schedule_confirm_handshake_required = 0;
	prCmd->data_transmission_start_timing = 0;
	prCmd->band_preference = 0;
	prCmd->ndp_idle_timer_paused = 0;

	prCmd->u4Category = 0;

	prDw = (struct IE_NAN_ASCC_DW *)&prCmd->aucEntry[offset];
	offset += set_dw_interval(prDw, CATEGORY_DW_2G, ucDwInterval);
	prCmd->u4Category |= BIT(prDw->schedule_category);
	prCmd->u2Length += sizeof(*prDw);

	prDw = (struct IE_NAN_ASCC_DW *)&prCmd->aucEntry[offset];
	offset += set_dw_interval(prDw, CATEGORY_DW_5G, ucDwInterval);
	prCmd->u4Category |= BIT(prDw->schedule_category);
	prCmd->u2Length += sizeof(*prDw);

	DBGLOG(NAN, DEBUG, "Set customized DW=%u (%s)", ucDwInterval, pcReason);
	nanProcessAsccCommand(prAdapter, aucResetDwCmd,
			      EXT_MSG_SIZE(aucResetDwCmd));
}

uint8_t nanAsccGetBackupCustomizedDw(struct ADAPTER *prAdapter)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);

	if (prScheduler->ucBckupDwInterval == 0)
		prScheduler->ucBckupDwInterval = 1;

	DBGLOG(NAN, DEBUG, "Get backup customized DW=%u",
	       prScheduler->ucBckupDwInterval);

	return prScheduler->ucBckupDwInterval;
}

void nanAsccSetBackupCustomizedDw(struct ADAPTER *prAdapter, uint8_t n)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);

	DBGLOG(NAN, DEBUG, "Set backup customized DW=%u", n);
	prScheduler->ucBckupDwInterval = n;
}

void nanDumpCustomNdpEntries(const char *pcLogString)
{
#ifdef DUMP_NAN_CUSTOM /* development debug only, not defined  */
	size_t i;
	size_t j;

	DBGLOG(NAN, DEBUG, "%s", pcLogString);
	for (i = 0; i < ARRAY_SIZE(gAsccRecord.arNdpEntry); i++) {
		for (j = 0; j < ARRAY_SIZE(gAsccRecord.arNdpEntry[0]); j++) {
			struct IE_NAN_ASCC_FAW *prFaw;

			prFaw = &gAsccRecord.arNdpEntry[i][j];
			DBGLOG(NAN, DEBUG,
			       "NdpEntry[%u][%u] cat=%u, op=%u, bitmap=%02x-%02x-%02x-%02x ch=%u",
			       i, j, prFaw->schedule_category,
			       prFaw->operation,
			       prFaw->byte[0],
			       prFaw->byte[1],
			       prFaw->byte[2],
			       prFaw->byte[3],
			       prFaw->ucOpChannel);
		}
	}
#endif
}

void nanDumpCustomConfig(struct ADAPTER *prAdapter,
			 const char *pcLogString)
{
#ifdef DUMP_NAN_CUSTOM /* development debug only, not defined  */
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;
	struct _NAN_NDL_CUSTOMIZED_T *prNdlCustomized;
	enum _ENUM_BAND_INDEX_T band;
	size_t i;

	DBGLOG(NAN, DEBUG, "%s", pcLogString);
	for (band = NAN_EXT_BAND_2G4; band < ARRAY_SIZE(gAsccRecord.arNdpEntry);
	     band++) {
		prNdlCustomized = prScheduler->arGlobalCustomized;
		DBGLOG(NAN, DEBUG,
		       "Global custom: band=%u set=%u, ch=%u, bitmap=0x%08x",
		       bandIdx[band],
		       prNdlCustomized[bandIdx[band]].fgBitmapSet,
		       prNdlCustomized[bandIdx[band]].ucOpChannel,
		       prNdlCustomized[bandIdx[band]].u4Bitmap);

		for (i = 0; i < NAN_MAX_CONN_CFG; i++) {
			prPeerSchRecord =
				nanSchedGetPeerSchRecord(prAdapter, i);
			prNdlCustomized = prPeerSchRecord->arCustomized;

			DBGLOG(NAN, DEBUG,
			       "Peer custom: band=%u set=%u, ch=%u, bitmap=0x%08x",
			       bandIdx[band],
			       prNdlCustomized[bandIdx[band]].fgBitmapSet,
			       prNdlCustomized[bandIdx[band]].ucOpChannel,
			       prNdlCustomized[bandIdx[band]].u4Bitmap);
		}

	}
#endif
}

/* A reset function similar to nanUpdateCustomizedNdpBitmap()
 * 1. Clear CATEGORY_NDP_FAW_*G entries in gAsccRecord
 * 2. Restore all things done in updatePeerNdpCustomizedSchedule
 * nanSchedCmdUpdateAvailability() is not invoked, it will be update later.
 */
void nanExtClearNdpCustom(struct ADAPTER *prAdapter)
{
	struct _NAN_SCHEDULER_T *prScheduler = nanGetScheduler(prAdapter);
	enum _ENUM_BAND_INDEX_T band;

	nanDumpCustomNdpEntries("Before clear");
	for (band = NAN_EXT_BAND_2G4;
	     band < ARRAY_SIZE(gAsccRecord.arNdpEntry); band++) {
		kalMemZero(&gAsccRecord.arNdpEntry[band][NAN_MAX_CONN_CFG],
			   sizeof(struct IE_NAN_ASCC_FAW));
	}
	nanDumpCustomNdpEntries("After clear");

	nanDumpCustomConfig(prAdapter, "Before clear");
	kalMemZero(prScheduler->arGlobalCustomized,
		   sizeof(prScheduler->arGlobalCustomized));
	cnmTimerStopTimer(prAdapter, &prScheduler->rAgingTimer);
	nanDumpCustomConfig(prAdapter, "After clear");
}

void nanExtClearPeerNdpCustom(struct ADAPTER *prAdapter, uint8_t *peerNMI)
{
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc;
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;
	uint32_t u4SchIdx;
	enum _ENUM_BAND_INDEX_T band;

	prPeerSchDesc = nanSchedSearchPeerSchDescByNmi(prAdapter, peerNMI);
	if (!prPeerSchDesc)
		return;

	u4SchIdx = prPeerSchDesc->u4SchIdx;
	prPeerSchRecord = nanSchedGetPeerSchRecord(prAdapter, u4SchIdx);
	if (!prPeerSchRecord)
		return;

	nanDumpCustomNdpEntries("Before clear");
	for (band = NAN_EXT_BAND_2G4;
	     band < ARRAY_SIZE(gAsccRecord.arNdpEntry); band++) {
		kalMemZero(&gAsccRecord.arNdpEntry[band][u4SchIdx],
			   sizeof(struct IE_NAN_ASCC_FAW));
	}
	nanDumpCustomNdpEntries("After clear");

	nanDumpCustomConfig(prAdapter, "Before clear");
	kalMemZero(prPeerSchRecord->arCustomized,
		   sizeof(prPeerSchRecord->arCustomized));
	cnmTimerStopTimer(prAdapter, &prPeerSchRecord->rAgingTimer);
	nanDumpCustomConfig(prAdapter, "After clear");
}

/* TODO: To be invoked by nanAsccBackToNormal() */
static void nanExtClearAllPeerNdpCustom(struct ADAPTER *prAdapter)
{
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;
	uint32_t u4SchIdx;
	enum _ENUM_BAND_INDEX_T band;

	nanDumpCustomNdpEntries("Before clear");

	for (u4SchIdx = 0; u4SchIdx < NAN_MAX_CONN_CFG; u4SchIdx++) {
		prPeerSchRecord = nanSchedGetPeerSchRecord(prAdapter, u4SchIdx);

		for (band = NAN_EXT_BAND_2G4;
		     band < ARRAY_SIZE(gAsccRecord.arNdpEntry); band++) {
			kalMemZero(&gAsccRecord.arNdpEntry[band][u4SchIdx],
				   sizeof(struct IE_NAN_ASCC_FAW));
		}
		cnmTimerStopTimer(prAdapter, &prPeerSchRecord->rAgingTimer);
	}
	nanDumpCustomNdpEntries("After clear");

	nanDumpCustomConfig(prAdapter, "Before clear");
	kalMemZero(prPeerSchRecord->arCustomized,
		   sizeof(prPeerSchRecord->arCustomized));
	nanDumpCustomConfig(prAdapter, "After clear");
}

uint32_t nanAsccBackToNormal(struct ADAPTER *prAdapter)
{
	nanRestoreTimelineMgmt(prAdapter);

	nanAsccSetCustomizedDw(prAdapter, 1, "BackToNormal");
	nanAsccSetFastConnect(prAdapter, TRUE, "BackToNormal");

	return WLAN_STATUS_SUCCESS;
}

/*
 * eReason: NAN_ASCC_REASON_SCHED_NEGO_COMPLETED_NDP,
 *	    NAN_ASCC_REASON_SCHED_NEGO_COMPLETED_OTHER;
 *	    NAN_ASCC_REASON_SCHED_CHANGED_WITHOUT_NEGO;
 *	    NAN_ASCC_REASON_SCHED_CHANGED_LEGACY_NAN;
 */
static void nanExtSendAsccAsyncEvent(struct ADAPTER *prAdapter,
				     enum NAN_ASCC_REASON eReason,
				     struct NAN_AVAIL_INFO *prAvailInfo,
				     size_t szAvailInfo)
{
	uint8_t aucBuf[NAN_MAX_EXT_DATA_SIZE] = {0};
	struct IE_NAN_ASCC_EVENT *prEvent = (struct IE_NAN_ASCC_EVENT *)aucBuf;
	struct IE_NAN_ASCC_FAW *prFaw;
	struct IE_NAN_ASCC_FAW *prFc;
	size_t i;
	size_t offset = 0;

	prEvent->ucNanOui = NAN_ASCC_EVT_OUI;
	prEvent->u2Length = sizeof(*prEvent) - ASCC_CMD_HDR_LEN;
	prEvent->ucMajorVersion = 2;
	prEvent->ucMinorVersion = 1;
	prEvent->ucRequestId = ASCC_ASYNC_EVENT_REQUEST_ID;

	/* FW uses 01 for generating event */
	prEvent->type = NAN_ASCC_PACKET_RESPONSE;
	prEvent->status = NAN_ASCC_STATUS_ASYNC_EVENT;
	prEvent->reason_code = eReason;

	prEvent->scheduling_method = NAN_SCHEDULE_METHOD_FW_MANAGED;
	prEvent->usage = NAN_SCHEDULE_USAGE_GENERAL;

	nanGetLocalNmi(prAdapter, prEvent->aucPeerNMIAddr);

	/* nanExtSendAscAsyncEvent */
	for (i = 0; i < szAvailInfo; i++) {
		prFaw = (struct IE_NAN_ASCC_FAW *)&prEvent->aucData[offset];
		if (prAvailInfo[i].rChnl.u4PrimaryChnl == 0)
			continue;
		if (NAN_IS_CHANNEL_2G(prAvailInfo[i].rChnl)) {
			prFc = getScheduleEntryPtr(CATEGORY_FC_2G);
			if (prAvailInfo[i].rChnl.u4PrimaryChnl ==
			    prFc->ucOpChannel &&
			    prAvailInfo[i].u4AvailMap == prFc->u4Bitmap)
				prFaw->schedule_category = CATEGORY_FC_2G;
			else
				prFaw->schedule_category = CATEGORY_NDP_FAW_2G;
		} else if (NAN_IS_CHANNEL_5G(prAvailInfo[i].rChnl)) {
			prFc = getScheduleEntryPtr(CATEGORY_FC_5G);
			if (prAvailInfo[i].rChnl.u4PrimaryChnl ==
			    prFc->ucOpChannel &&
			    prAvailInfo[i].u4AvailMap == prFc->u4Bitmap)
				prFaw->schedule_category = CATEGORY_FC_5G;
			else
				prFaw->schedule_category = CATEGORY_NDP_FAW_5G;
		} else if (NAN_IS_CHANNEL_6G(prAvailInfo[i].rChnl)) {
			prFaw->schedule_category = CATEGORY_NDP_FAW_6G;
		}

		prEvent->u4Category |= BIT(prFaw->schedule_category);
		prFaw->operation = NAN_SCHEDULE_ENTRY_ADD;
		prFaw->u4Bitmap = prAvailInfo[i].u4AvailMap;
		prFaw->ucOpChannel = prAvailInfo[i].rChnl.u4PrimaryChnl;
		prEvent->u2Length += sizeof(*prFaw);
		offset += sizeof(*prFaw);
	}

	/* Collect DW */
	for (i = CATEGORY_DW_2G; i <= CATEGORY_DW_6G;
	     i += CATEGORY_DW_5G - CATEGORY_DW_2G) {
		if ((gAsccRecord.custom_schedule_entry & BIT(i)) == 0)
			continue;

		kalMemCopy(&prEvent->aucData[offset], getScheduleEntryPtr(i),
			   getScheduleEntrySize(i));
		prEvent->u4Category |= BIT(i);
		prEvent->u2Length += getScheduleEntrySize(i);
		offset += getScheduleEntrySize(i);
	}

	/* Collect USD */
	for (i = CATEGORY_USD_2G; i <= CATEGORY_USD_5G;
	     i += CATEGORY_USD_5G - CATEGORY_USD_2G) {
		if ((gAsccRecord.custom_schedule_entry & BIT(i)) == 0)
			continue;

		kalMemCopy(&prEvent->aucData[offset], getScheduleEntryPtr(i),
			   getScheduleEntrySize(i));
		prEvent->u4Category |= BIT(i);
		prEvent->u2Length += getScheduleEntrySize(i);
		offset += getScheduleEntrySize(i);
	}

	/* Collect SD */
	for (i = CATEGORY_SD_2G; i <= CATEGORY_SD_5G;
	     i += CATEGORY_SD_5G - CATEGORY_SD_2G) {
		if ((gAsccRecord.custom_schedule_entry & BIT(i)) == 0)
			continue;

		kalMemCopy(&prEvent->aucData[offset], getScheduleEntryPtr(i),
			   getScheduleEntrySize(i));
		prEvent->u4Category |= BIT(i);
		prEvent->u2Length += getScheduleEntrySize(i);
		offset += getScheduleEntrySize(i);
	}

	dumpAsccEvent(prEvent);
	dumpAsccScheduleEntry(prEvent->aucData, ASCC_EVENT_BODY_SIZE(prEvent));
	nanExtSendIndication(prAdapter, aucBuf, ASCC_EVENT_SIZE(prEvent));
}

void nanExtUpdateAvailabilityIndication(struct ADAPTER *prAdapter)
{
	enum ENUM_BAND eBand;
	struct NAN_AVAIL_INFO arAvailInfo[5] = {0};
	uint8_t aucPeerNMIAddr[MAC_ADDR_LEN] = {0};
	uint32_t n = 0;

	nanGetLocalNmi(prAdapter, aucPeerNMIAddr);
	for (eBand = BAND_2G4; eBand < BAND_NUM; eBand++) {
		n += nanGetCurrentNdpSchedule(prAdapter, aucPeerNMIAddr,
					     eBand, &arAvailInfo[n],
					     ARRAY_SIZE(arAvailInfo) - n);
	}

	nanExtSendAsccAsyncEvent(prAdapter,
				 NAN_ASCC_REASON_SCHED_NEGO_COMPLETED_NDP,
				 arAvailInfo, ARRAY_SIZE(arAvailInfo));
}

/* Check active peers to decide whether to switch system to PS mode.
 * This function might be called by
 * 1. nanProcessASCC() for isFrUsage(), which might change PS state per NDL
 * 2. nanSchedDropResources() when Peer Schedule Record invalidated, which might
 * free the last active peer
 */
void nanExtCheckSchedule(struct ADAPTER *prAdapter)
{
	u_int8_t fgMayEnterPS = FALSE;
	uint8_t ucDwIntgerval;
	uint8_t ucBackupPowerSavingDw;
	struct _NAN_SCHEDULER_T *prNanScheduler = nanGetScheduler(prAdapter);

	fgMayEnterPS = nanGetActivePeerNum(prAdapter) == 0;
	fgMayEnterPS &= nanGetPowerSavingPeerNum(prAdapter) != 0;

	DBGLOG(NAN, INFO,
	       "Remaining active peer=%u, peer in PS=%u, fgMayEnterPS=%u\n",
	       nanGetActivePeerNum(prAdapter),
	       nanGetPowerSavingPeerNum(prAdapter),
	       fgMayEnterPS);

	/* No active peer AND some peer is sleeping */
	if (fgMayEnterPS && nanIsPowerSavingDwAllowed(prAdapter, FALSE)) {
		ucDwIntgerval = nanAsccGetCustomizedDw(prAdapter);

		ucBackupPowerSavingDw = prNanScheduler->ucPowerSavingDwInterval;

		if (ucDwIntgerval == 1 && ucBackupPowerSavingDw > 1) {
			DBGLOG(NAN, INFO,
			       "May enter PS, disable FC and set DW=%u, disable FC\n",
			       ucBackupPowerSavingDw);

			nanAsccSetCustomizedDw(prAdapter, ucBackupPowerSavingDw,
					       "Check schedule");
			nanAsccSetFastConnect(prAdapter, FALSE,
					      "Check schedule");
		}
	}
}
#endif
