/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

/*
 ** Id: /nan/nan_ext_fr.c
 */

/*! \file   "nan_ext_fr.c"
 *  \brief  This file defines the procedures handling Fast Recovery commands.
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
#include <linux/rtc.h>
#include <linux/kobject.h>
#include <linux/string.h>
#include <linux/sysfs.h>
#include <linux/module.h>
#include <linux/init.h>
#include <linux/net.h>

#include "nan_ext_fr.h"

#if CFG_SUPPORT_NAN_EXT

struct NanExt {
	uint32_t u4FastRecoveryId; /* Store request ID from framework */
	uint32_t u4SetFastRecoveryPS; /* Log timestamp of entering PS in sec */
};

/**
 * associating prNDL with
 * prNDP->ucNdlIndex == prNanExt - g_rFrConfig
 * prAdapter->rDataPathInfo.arNDL[prNDP->ucNdlIndex]
 */
struct NanExt g_rFrConfig[NAN_MAX_SUPPORT_NDL_NUM];

static uint32_t nanFrDeviceEntryHandler(struct ADAPTER *prAdapter,
				const struct IE_NAN_FR_DEVICE_ENTRY *fr_device)
{
	DBGLOG(NAN, DEBUG, "Parsing FR device entry, consuming %zu bytes\n",
	       sizeof(struct IE_NAN_FR_DEVICE_ENTRY));
	DBGLOG_HEX(NAN, DEBUG, fr_device,
		   sizeof(struct IE_NAN_FR_DEVICE_ENTRY));

	DBGLOG(NAN, DEBUG,
	       "Device ID: %u\n", fr_device->device_id);
	DBGLOG(NAN, DEBUG, "reserved: %u\n", fr_device->reserved);
	DBGLOG(NAN, DEBUG, "Peer NMI: " MACSTR "\n",
	       MAC2STR(fr_device->aucPeerNMIAddr));

	/* TODO: Need to find the default entry to allow QA easy testing */

	return sizeof(struct IE_NAN_FR_DEVICE_ENTRY);
}

static uint32_t nanParseFrDeviceEntry(struct ADAPTER *prAdapter,
			      const struct IE_NAN_FR_DEVICE_ENTRY *fr_device,
			      uint32_t size)
{
	uint32_t offset = 0;

	while (offset + sizeof(struct IE_NAN_FR_DEVICE_ENTRY) <= size) {
		DBGLOG(NAN, DEBUG,
		       "Parsing FR device id %u, remaining: %u\n",
		       fr_device->device_id, size - offset);

		offset += nanFrDeviceEntryHandler(prAdapter, fr_device);
		fr_device++;
	}

	return offset;
}

static const char *fr_type_str(uint8_t i)
{
	/* enum NAN_FR_PACKET_TYPE */
	static const char * const fr_type_string[] = {
		[0] = "Request",
		[1] = "Response",
		[2] = "Reserved",
		[3] = "Reserved",
	};

	if (likely(i < ARRAY_SIZE(fr_type_string)))
		return fr_type_string[i];

	return "Invalid";
}

static const char *fr_subtype_str(uint8_t type, uint8_t subtype)
{
	/* enum NAN_FR_PACKET_SUBTYPE */
	static const char *subtype_string[][4] = {
		{ /* type 0 (Request) */
			[0] = "Remove the devices from list",
			[1] = "Remove all",
			[2] = "Check device list",
			[3] = "Reserved",
		},
		{ /* type 1 (Response) */
			[0] = "Success",
			[1] = "Fail",
			[2] = "Asynchronous event",
			[3] = "Reserved",
		},
	};

	if (type < ARRAY_SIZE(subtype_string) &&
	    subtype < ARRAY_SIZE(subtype_string[0]))
		return subtype_string[type][subtype];

	return "Invalid";
}

/**
 * nanProcessFR() - Process FR command from framework
 * @prAdapter: pointer to adapter
 * @buf: buffer holding command and to be filled with response message
 * @u4Size: buffer size of passsed-in buf
 *
 * Context:
 *   The response shall be filled back into the buf in binary format
 *   to be replied to framework,
 *   The binary array will be translated to hexadecimal string in
 *   nanExtParseCmd().
 *   The u4Size shal be checked when filling the response message.
 *
 * Return:
 * WLAN_STATUS_SUCCESS on success;
 * WLAN_STATUS_FAILURE on fail;
 * WLAN_STATUS_PENDING to wait for event from firmware and run OID complete
 */
uint32_t nanProcessFR(struct ADAPTER *prAdapter, const uint8_t *buf,
		      size_t u4Size)
{
	struct IE_NAN_FR_EVENT *e = (struct IE_NAN_FR_EVENT *)buf;
	uint32_t offset = 0;

	DBGLOG(NAN, DEBUG, "Consuming %zu bytes\n",
	       sizeof(struct IE_NAN_FR_EVENT));
	DBGLOG_HEX(NAN, INFO, buf, sizeof(struct IE_NAN_FR_EVENT));

	DBGLOG(NAN, DEBUG, "OUI: %d(%02X) (%s)\n",
		e->ucNanOui, e->ucNanOui, oui_str(e->ucNanOui));
	DBGLOG(NAN, DEBUG, "Length: %d\n", e->u2Length);
	DBGLOG(NAN, DEBUG, "v%d.%d\n", e->ucMajorVersion, e->ucMinorVersion);
	DBGLOG(NAN, DEBUG, "ReqId: %d\n", e->ucRequestId);
	DBGLOG(NAN, DEBUG, "Type: %u (%s)\n", e->type, fr_type_str(e->type));
	DBGLOG(NAN, DEBUG, "SubType: %u (%s)\n",
		e->subtype, fr_subtype_str(e->type, e->subtype));
	DBGLOG(NAN, DEBUG, "DevNum: %u\n", e->ucNumDev);

	if (sizeof(struct IE_NAN_FR_DEVICE_ENTRY) * e->ucNumDev >
	    FR_EVENT_BODY_SIZE(e)) {
		DBGLOG(NAN, WARN, "DevNum too large: %lu * %u > %lu\n",
		       sizeof(struct IE_NAN_FR_DEVICE_ENTRY) * e->ucNumDev,
		       e->ucNumDev, FR_EVENT_BODY_SIZE(e));
	}
	offset += OFFSET_OF(struct IE_NAN_FR_EVENT, arDevice);
	offset += nanParseFrDeviceEntry(prAdapter, e->arDevice,
					FR_EVENT_BODY_SIZE(e));

	/* Entrance */
	/* 3B1D0002010198027426C5727502F7FD727DBF81090000000000060503089505 */

	/* Terminate */
	/* 3B150002010138027426C5727502F7FD727DBF0100000000 */

	return WLAN_STATUS_SUCCESS;
}

static void dumpFrResponse(struct IE_NAN_FR_EVENT *r)
{
	uint32_t i;

	DBGLOG(NAN, DEBUG, "OUI: %d(%02X) (%s)\n",
	       r->ucNanOui, r->ucNanOui, oui_str(r->ucNanOui));
	DBGLOG(NAN, DEBUG, "Length: %d\n", r->u2Length);
	DBGLOG(NAN, DEBUG, "v%d.%d\n", r->ucMajorVersion, r->ucMinorVersion);
	DBGLOG(NAN, DEBUG, "ReqId: %d\n", r->ucRequestId);
	DBGLOG(NAN, DEBUG, "Type: %d (%s)\n",
	       r->type, fr_type_str(r->type));
	DBGLOG(NAN, DEBUG, "Subtype: %d (%s)\n",
	       r->subtype, fr_subtype_str(r->type, r->subtype));
	DBGLOG(NAN, DEBUG, "NumDev: %d\n", r->ucNumDev);

	for (i = 0; i < r->ucNumDev; i++) {
		DBGLOG(NAN, DEBUG, "device_id: %d, PeerNMI: " MACSTR "\n",
		       r->arDevice[i].device_id,
		       MAC2STR(r->arDevice[i].aucPeerNMIAddr));
	}
}

/* Send Fast Recovery event on removing a specific device */
static uint32_t nanIndicateFrDeleted(struct ADAPTER *prAdapter,
				     struct _NAN_NDL_INSTANCE_T *prNDL)
{
	uint8_t ucRequestId;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t buf[NAN_MAX_EXT_DATA_SIZE];
	struct IE_NAN_FR_EVENT *prResponse = (struct IE_NAN_FR_EVENT *)buf;

	prResponse->ucNanOui = NAN_FR_EVT_OUI;
	prResponse->u2Length =
		sizeof(struct IE_NAN_FR_EVENT) - FR_EVENT_HDR_LEN +
		sizeof(struct IE_NAN_FR_DEVICE_ENTRY[1]);
	prResponse->ucMajorVersion = 2;
	prResponse->ucMinorVersion = 1;
	if (nanExtGetFr(prNDL, &ucRequestId, NULL))
		prResponse->ucRequestId = ucRequestId;
	prResponse->type = NAN_FR_PACKET_RESPONSE;
	prResponse->subtype = NAN_FR_RESPONSE_ASYNC;
	prResponse->ucNumDev = 1;
	prResponse->arDevice[0].device_id = prNDL->ucIndex;
	COPY_MAC_ADDR(prResponse->arDevice[0].aucPeerNMIAddr,
		      prNDL->aucPeerMacAddr);

	nanExtSendIndication(prAdapter, prResponse, EXT_MSG_SIZE(prResponse));
	return rStatus;
}

/**
 * Call on
 * 1. framework requested to check Fast Recovery status check
 * 2. the new Fast Recovery device is successfully resigtered
 * to send a Fast Recovery event.
 */
uint32_t nanIndicateActiveFrResponse(struct ADAPTER *prAdapter,
				uint8_t ucRequestId,
				enum NAN_FR_PACKET_TYPE type,
				enum NAN_FR_PACKET_SUBTYPE subtype)
{
	uint8_t buf[NAN_MAX_EXT_DATA_SIZE];
	struct IE_NAN_FR_EVENT *prResponse;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint8_t *pucNumDev;
	uint16_t *pu2Length;
	uint8_t ucNumNDL;
	uint32_t u4NdlIdx;
	uint32_t u4SetFastRecoveryPS;

	DBGLOG(NAN, DEBUG, "request=%u type=%u subtype=%u\n",
	       ucRequestId, type, subtype);

	/* Get a buffer to fill response */
	prResponse = (struct IE_NAN_FR_EVENT *)buf;

	prResponse->ucNanOui = NAN_FR_EVT_OUI;
	prResponse->u2Length =
		sizeof(struct IE_NAN_FR_EVENT) - FR_EVENT_HDR_LEN;
	DBGLOG(NAN, TRACE, "u2Length = %u (%zu-%lu)\n",
	       prResponse->u2Length,
	       sizeof(struct IE_NAN_FR_EVENT), FR_EVENT_HDR_LEN);
	/* Larger than allocated buffer size */
	if (EXT_MSG_SIZE(prResponse) > NAN_MAX_EXT_DATA_SIZE) {
		rStatus = WLAN_STATUS_FAILURE;
		goto done;
	}

	prResponse->ucMajorVersion = 2;
	prResponse->ucMinorVersion = 2;

	prResponse->ucRequestId = ucRequestId;
	prResponse->type = type;
	prResponse->subtype = subtype;
	prResponse->ucNumDev = 0;
	pucNumDev = &prResponse->ucNumDev;
	pu2Length = &prResponse->u2Length;
	ucNumNDL = kal_min_t(uint8_t, NAN_MAX_SUPPORT_NDL_NUM,
			     prAdapter->rWifiVar.ucNanMaxNdpSession);

	for (u4NdlIdx = 0; u4NdlIdx < ucNumNDL; u4NdlIdx++) {
		struct _NAN_NDL_INSTANCE_T *prNDL;

		prNDL = &prAdapter->rDataPathInfo.arNDL[u4NdlIdx];
		u4SetFastRecoveryPS = 0;
		if (!prNDL->fgNDLValid ||
		    !nanExtGetFr(prNDL, NULL, &u4SetFastRecoveryPS) ||
		    u4SetFastRecoveryPS == 0)
			continue;

		DBGLOG(NAN, DEBUG, "Add #%d FR schedule record %d\n",
		       *pucNumDev, u4NdlIdx);
		prResponse->arDevice[*pucNumDev].device_id = prNDL->ucIndex;
		COPY_MAC_ADDR(prResponse->arDevice[*pucNumDev].aucPeerNMIAddr,
			      prNDL->aucPeerMacAddr);
		(*pucNumDev)++;
		*pu2Length += sizeof(struct IE_NAN_FR_DEVICE_ENTRY);
	}

	/* log to verify the result */
	dumpFrResponse(prResponse);

	/* TODO: Confirm the result */
	/* 0 3b 23 00 02 01 01 05 26 02 2a 76 5b 7a 1b 29 01 00 00 00 00 06 00
	 * 00 00 95 00 05 00 03 00 00 95 08 fc fc ff 7f 05 00 00 08 00
	 */

	/* Reuse the buffer from passed in from HAL */
	DBGLOG(NAN, DEBUG, "Copy %zu bytes\n", EXT_MSG_SIZE(prResponse));

	nanExtSendIndication(prAdapter, prResponse, EXT_MSG_SIZE(prResponse));

done:
	return rStatus;
}

void nanExtResetNdlConfig(struct _NAN_NDL_INSTANCE_T *prNDL)
{
	if (prNDL->ucIndex >= ARRAY_SIZE(g_rFrConfig))
		return;

	kalMemZero(&g_rFrConfig[prNDL->ucIndex],
		   sizeof(g_rFrConfig[prNDL->ucIndex]));
}

/**
 * Get the request id and timestamp set on entering FR PS associated to the NDL
 * Return: TRUE if retrieved
 */
u_int8_t nanExtGetFr(struct _NAN_NDL_INSTANCE_T *prNDL, uint8_t *ucRequestId,
		     uint32_t *u4SetFastRecoveryPS)
{
	struct NanExt *prNanExt;

	if (!prNDL || prNDL->ucIndex >= ARRAY_SIZE(g_rFrConfig))
		return FALSE;

	prNanExt = &g_rFrConfig[prNDL->ucIndex];
	if (ucRequestId)
		*ucRequestId = prNanExt->u4FastRecoveryId;
	if (u4SetFastRecoveryPS)
		*u4SetFastRecoveryPS = prNanExt->u4SetFastRecoveryPS;

	DBGLOG(NAN, DEBUG, "Get FR %u req=%u time=%u\n", prNDL->ucIndex,
	       prNanExt->u4FastRecoveryId, prNanExt->u4SetFastRecoveryPS);
	return TRUE;
}

static uint8_t nanGetActiveNdpBitmap(struct ADAPTER *prAdapter,
				     struct _NAN_NDL_INSTANCE_T *prNDL)
{
	uint8_t acNdpBitmap[NAN_MAX_SUPPORT_NDP_NUM + 1] = {0};
	struct _NAN_NDP_INSTANCE_T *prNDP;
	uint8_t b8ActiveNdpBitmap = 0;
	size_t i;

	_Static_assert(ARRAY_SIZE(prNDL->arNDP) <= NAN_MAX_SUPPORT_NDP_NUM,
		      "Inconsistent NDP array size");

	for (i = 0; i < ARRAY_SIZE(prNDL->arNDP); i++) {
		prNDP = &prNDL->arNDP[i];

		acNdpBitmap[i] = '0' + prNDP->fgNDPValid;
		if (!prNDP->fgNDPValid)
			continue;

		b8ActiveNdpBitmap |= BIT(i);
	}

	DBGLOG(NAN, INFO, "Current active of NDL[%u] NDP=%s\n",
	       prNDL->ucIndex, acNdpBitmap);
	return b8ActiveNdpBitmap;
}

/**
 * nanExtSetFrPs() - Update FR ID and timestamp of the corresponding NDL
 * @prNDL: pointer to NDL
 * @ucRequestId: Fast Recovery request ID
 * @u8BootTime: Time in the unit of microseconds since system boot up
 *
 * 1. Backup schedule,
 * 2. Change DW interval
 * 3. Change role settings
 */
u_int8_t nanExtSetFrPs(struct ADAPTER *prAdapter,
		       struct _NAN_NDL_INSTANCE_T *prNDL,
		       struct IE_NAN_ASCC_CMD *cmd, u_int8_t fgEnterSleep)
{
	struct NanExt *prNanExt;

	uint8_t ucRequestId = cmd->ucRequestId;
	uint64_t u8BootTime = 0;
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;


	if (!prNDL || prNDL->ucIndex >= ARRAY_SIZE(g_rFrConfig) ||
	    !prNDL->fgNDLValid)
		return FALSE;

	/* nanAsccFrGetPeerNmi() */

	prPeerSchRecord = nanSchedLookupPeerSchRecord(prAdapter,
						      prNDL->aucPeerMacAddr);
	if (fgEnterSleep) {
		u8BootTime = kalGetBootTime();

		prNanExt = &g_rFrConfig[prNDL->ucIndex];
		prNanExt->u4FastRecoveryId = ucRequestId;
		prNanExt->u4SetFastRecoveryPS =
			(uint32_t)(u8BootTime / USEC_PER_SEC);

		if (prPeerSchRecord) {
			nanSetPeerPowerSaving(prPeerSchRecord, TRUE);

			/* When NDP freed in nanDataFreeNdp, check this bitmap,
			 * if matched, set this NDL to FR PS again to enter PS
			 */
			DBGLOG(NAN, INFO, "Entering PS, active NDP snapshot");
			prPeerSchRecord->b8NdpPsSnapshot =
				nanGetActiveNdpBitmap(prAdapter, prNDL);
		}
		/**
		 * TODO:
		 * 1. Back up timestamp/channel info, from prNDL?
		 *    Considering the case of multiple channel info combination
		 * 2. Set as customized to let nanSchedPeerUpdateCommonFAW use
		 *    customized schedule.
		 *    nanAsccParseScheduleEntry
		 *    |-- updatePeerNdpCustomizedSchedule
		 *        |-- nanUpdateFastRecovery
		 *        |   |-- nanExtSetFrPs <--HERE
		 *        |-- nanUpdate(Peer|Globao)CustomizedNdp
		 *            |-- nanSchedPeerUpdateCommonFAW
		 *                |-- nanCustomizedNdp
		 *                    |-- nanCustomizedPeerNdp
		 *                    |   |-- prNdlCustomized->fgBitmapSet
		 *                    |   |-- prNdlCustomized->ucOpChannel
		 *                    |   |-- NAN_TIMELINE_SET
		 *                    |-- nanCustomizedGlobalNdp
		 *                        |-- prNdlCustomized->fgBitmapSet
		 *                        |-- prNdlCustomized->ucOpChannel
		 *                        |-- NAN_TIMELINE_SET
		 *
		 * 2. Save DW interval
		 * 3. Save role settings
		 * 4. if no non-sleeping NDP
		 *    Set DW interval
		 *    Set role settings
		 */
		DBGLOG(NAN, INFO,
		       "FR req=%u ucIdx=%u, set PS=%d, time=%u\n",
		       ucRequestId, prNDL->ucIndex,
		       prPeerSchRecord ? prPeerSchRecord->fgInPowerSaving : -1,
		       prNanExt->u4SetFastRecoveryPS);
	} else {
		prNanExt = &g_rFrConfig[prNDL->ucIndex];
		prNanExt->u4FastRecoveryId = ucRequestId;
		prNanExt->u4SetFastRecoveryPS = 0; /* not in sleeping */
		if (prPeerSchRecord) {
			nanSetPeerPowerSaving(prPeerSchRecord, FALSE);
			prPeerSchRecord->b8NdpPsSnapshot = 0;
		}

		DBGLOG(NAN, INFO,
		       "FR req=%u ucIdx=%u, set PS=%d time=%u\n",
		       ucRequestId, prNDL->ucIndex,
		       prPeerSchRecord ? prPeerSchRecord->fgInPowerSaving : -1,
		       prNanExt->u4SetFastRecoveryPS);
		/* TODO:
		 * 1. Restore backup schedule, how to ?
		 * 2. Perform reschedule
		 *
		 * Optional (if this is the only non-sleeping NDP)
		 * 3. Change DW interval
		 * 4. Change role settings
		 */

		if (cmd->usage == NAN_SCHEDULE_USAGE_FR) {
			nanExtTerminateApNan(prAdapter,
					     NAN_ASC_EVENT_ASCC_END_PS);
		}
	}
	return TRUE;
}

/* Called by nanDataFreeNdp(), may enter PS for this NDL again  */
void nanExtCheckNdlContext(struct ADAPTER *prAdapter,
			   struct _NAN_NDL_INSTANCE_T *prNDL)
{
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRecord;
	uint8_t acNdpBitmap[NAN_MAX_SUPPORT_NDP_NUM + 1] = {0};
	struct _NAN_NDP_INSTANCE_T *prNDP;
	size_t i;
	uint8_t b8ActiveNdpBitmap;
	uint8_t b8NdpPsSnapshot = 0;
	struct _NAN_PEER_SCH_DESC_T *prPeerSchDesc;

	for (i = 0; i < ARRAY_SIZE(prNDL->arNDP); i++) {
		prNDP = &prNDL->arNDP[i];

		acNdpBitmap[i] = '0' + prNDP->fgNDPValid;
	}

	DBGLOG(NAN, INFO, "Remaining active NDP=%s\n", acNdpBitmap);

	b8ActiveNdpBitmap = nanGetActiveNdpBitmap(prAdapter, prNDL);

	prPeerSchRecord = nanSchedLookupPeerSchRecord(prAdapter,
						      prNDL->aucPeerMacAddr);
	if (prPeerSchRecord)
		b8NdpPsSnapshot = prPeerSchRecord->b8NdpPsSnapshot;
	/* The remaining active NDP bitmap == the snapshot when entering PS */
	if (b8NdpPsSnapshot && b8NdpPsSnapshot == b8ActiveNdpBitmap) {
		DBGLOG(NAN, INFO, "Back to PS for NDL %u\n", prNDL->ucIndex);

		nanSetPeerPowerSaving(prPeerSchRecord, TRUE);
		nanExtCheckSchedule(prAdapter);

		/* Release unused slots */
		prPeerSchDesc = nanSchedSearchPeerSchDescByNmi(prAdapter,
					       prNDL->aucPeerMacAddr);
		if (!prPeerSchDesc) {
			DBGLOG(NAN, ERROR, "prPeerSchDesc is NULL\n");
			return;
		}

		nanSchedPeerUpdateCommonFAW(prAdapter, prPeerSchDesc->u4SchIdx);
		nanSchedReleaseUnusedCommitSlot(prAdapter);
		nanSchedCmdUpdateAvailability(prAdapter);
	}
}

struct _NAN_NDL_INSTANCE_T *nanExtGetReusedNdl(struct ADAPTER *prAdapter)
{
	uint8_t ucNdlIndex;
	struct _NAN_NDL_INSTANCE_T *prNDL = NULL;
	struct _NAN_NDL_INSTANCE_T *prOldestFrNDL = NULL;
	uint8_t ucNumNDL = kal_min_t(uint8_t, NAN_MAX_SUPPORT_NDL_NUM,
				     prAdapter->rWifiVar.ucNanMaxNdpSession);

#if (ENABLE_NDP_UT_LOG == 1)
	DBGLOG(NAN, DEBUG, "Enter, ucNumNDL=%u\n", ucNumNDL);
#endif

	for (ucNdlIndex = 0; ucNdlIndex < ucNumNDL; ucNdlIndex++) {
		prNDL = &prAdapter->rDataPathInfo.arNDL[ucNdlIndex];

		if (g_rFrConfig[prNDL->ucIndex].u4SetFastRecoveryPS &&
		    (!prOldestFrNDL ||
		     g_rFrConfig[prNDL->ucIndex].u4SetFastRecoveryPS <
		     g_rFrConfig[prOldestFrNDL->ucIndex].u4SetFastRecoveryPS)) {
			DBGLOG(NAN, DEBUG, "Reuse FR NDL %u\n", ucNdlIndex);
			prOldestFrNDL = prNDL;
		}
	}

	if (prOldestFrNDL) { /* Use oldest in FR state if available */
		nanIndicateFrDeleted(prAdapter, prOldestFrNDL);
		/* TODO: would the deleted ID == new allocated ID
		 * confuse the framework handler?
		 */
		/* Reset FR and customized NDP FAW */
		kalMemZero(&g_rFrConfig[prOldestFrNDL->ucIndex],
			   sizeof(g_rFrConfig[prOldestFrNDL->ucIndex]));

		/* AScC non-social customized FAW only handled by driver,
		 * no need to sync to firmware
		 */
		nanExtClearCustomNdpFaw(prOldestFrNDL->ucIndex);

		return prOldestFrNDL;
	}
	return NULL;
}

static size_t set_dw_enable(struct IE_NAN_ASCC_DW *prDw,
			    uint8_t ucCategory, u_int8_t fgEnable)
{
	uint8_t ucOpChannel = g_r2gDwChnl.u4PrimaryChnl;
	uint8_t ucStartOffset = 0;

	if (ucCategory == CATEGORY_DW_2G) {
		ucOpChannel = g_r2gDwChnl.u4PrimaryChnl;
		ucStartOffset = 0; /* in unit of 16 TU */
	} else if (ucCategory == CATEGORY_DW_5G) {
		ucOpChannel = g_r5gDwChnl.u4PrimaryChnl;
		ucStartOffset = 8; /* in unit of 16 TU */
	} else {
		return 0;
	}

	prDw->schedule_category = ucCategory;
	prDw->ucOpChannel = ucOpChannel;
	prDw->start_offset = ucStartOffset;
	prDw->operation = NAN_SCHEDULE_ENTRY_ADD;
	prDw->discovery_beacon_enabled = fgEnable;

	if (fgEnable)
		prDw->dw_wakeup_interval = 1; /* 512 TU */
	else
		prDw->dw_wakeup_interval = 5; /* 8192 TU */

	return sizeof(*prDw);
}

static size_t set_faw_enable(struct IE_NAN_ASCC_FAW *prFaw,
			     uint8_t ucCategory, u_int8_t fgEnable)
{
	uint8_t ucOpChannel = g_r2gDwChnl.u4PrimaryChnl;
	uint8_t ucStartOffset = 0;

	if (ucCategory == CATEGORY_NDP_FAW_2G) {
		ucOpChannel = g_r2gDwChnl.u4PrimaryChnl;
		ucStartOffset = 0; /* in unit of 16 TU */
	} else if (ucCategory == CATEGORY_NDP_FAW_5G) {
		ucOpChannel = g_r5gDwChnl.u4PrimaryChnl;
		ucStartOffset = 8; /* in unit of 16 TU */
#if (CFG_SUPPORT_NAN_6G == 1)
	} else if (ucCategory == CATEGORY_NDP_FAW_6G) {
		ucOpChannel = g_r6gDefChnl.u4PrimaryChnl;
#endif
	} else {
		return 0;
	}

	prFaw->schedule_category = ucCategory;
	prFaw->operation = NAN_SCHEDULE_ENTRY_ADD;
	prFaw->ucOpChannel = ucOpChannel;

	if (!fgEnable)
		prFaw->u4Bitmap = 0;

	return sizeof(*prFaw);
}

/**
 * AScC Power-save: usage=0b'0110 NAN_SCHEDULE_USAGE_ASCC_PS
 * AP-Based NAN Power-save: usage=0b'1000, NAN_SCHEDULE_USAGE_APNAN_PS
 *
 * iwpriv wlan0 driver "NAN_SETPS PurePs1"
 * iwpriv wlan0 driver "NAN_SETPS PurePs0"
 * iwpriv wlan0 driver "NAN_SETPS ApNanPs1"
 * iwpriv wlan0 driver "NAN_SETPS ApNanPs0"
 *
 * AScC PS with FR: usage=0b'1001, NAN_SCHEDULE_USAGE_ASCC_PS_FR
 * Tests:
 * 7.1 Enter FR PS w/o AP
 * 7.2 (7.1) Terminate FR PS w/o AP
 * AP-NAN PS with FR: usage=0b'1010, NAN_SCHEDULE_USAGE_APNAN_PS_FR
 * Tests:
 * 7.3 Enter FR PS w/ same 2.4G AP
 * 7.4 (7.3) Terminate FR PS w/ same 2.4G AP
 *
 * 7.5 Enter FR PS w/ same 5G AP
 * 7.6 (7.5) Terminate FR PS w/ same 5G AP
 *
 * [Terminate PS by QuickShar]
 * 7.7 (7.1) Terminate FR from the FR enabled initiator w/o AP
 * 7.8 (7.1) Terminate FR from the FR enabled responder w/o AP
 * 7.9 (7.1) Terminate FR from FR not enabled device w/o AP
 *
 * 7.10 (7.3) Terminate FR from FR enabled initiator w/ same 2.4G AP
 * 7.11 (7.3) Terminate FR from FR enabled responder w/ same 2.4G AP
 * 7.12 (7.3) Terminate FR from FR not enabled device w/ same 2.4G AP
 *
 * 7.13 (7.3) Terminate FR from FR enabled initiator w/ different 2.4G AP
 * 7.14 (7.3) Terminate FR from FR enabled responder w/ different 2.4G AP
 * 7.15 (7.3) Terminate FR from FR not enabled device w/ different 2.4G AP
 *
 * 7.16 (7.5) Terminate FR from FR enabled initiator w/ same 5G AP
 * 7.17 (7.5) Terminate FR from FR enabled responder w/ same 5G AP
 * 7.18 (7.5) Terminate FR from FR not enabled device w/ same 5G AP
 *
 * 7.19 (7.5) Terminate FR from FR enabled initiator w/ different 5G AP
 * 7.20 (7.5) Terminate FR from FR enabled responder w/ different 5G AP
 * 7.21 (7.5) Terminate FR from FR not enabled device w/ different 5G AP
 *
 * [Status changed]
 * 7.22 (7.1) DUT got 5GHz AP connection, terminate PS on initiator
 * 7.23 (7.1) DUT got 5GHz AP connection, terminate PS on responder
 * 7.24 (7.3) DUT got AP disconnected, terminate PS on initiator
 * 7.25 (7.1) Peer got 5GHz AP connection, terminate PS on initiator
 * 7.26 (7.1) Peer got 5GHz AP connection, terminate PS on responder
 * 7.27 (7.7) Peer got 5GHz AP connection, terminate PS on initoraor
 * 7.28 (7.5) Peer got AP disconnected, terminate PS on initiator
 * 7.29 FR w/ DUT performing remaining NDP
 * 7.30 FR restoring combination of 6G and 6G NAN device and STD+ devices only
 * 7.31 FR restoring combination of at least 1 non-STD+ devices
 */
int nan_ext_set_fr_powersave(struct ADAPTER *prAdapter,
			  char *pcCommand, int32_t i4TotalLen)
{
	/* Call  */
	uint32_t u4BufLen;
	struct NanExtCmdMsg extCmd = {0};
	uint8_t aucOwnMac[MAC_ADDR_LEN] = {0};
	uint8_t aucPeerMac[MAC_ADDR_LEN] = {0};
	uint8_t i;
	uint32_t u4Idx;
	struct _NAN_PEER_SCHEDULE_RECORD_T *prPeerSchRec;
	/* mtk_cfg80211_vendor_nan_ext */
	struct IE_NAN_ASCC_CMD *c = (struct IE_NAN_ASCC_CMD *)extCmd.data;
	struct IE_NAN_ASCC_DW *prDw;
	size_t offset = 0;

	/* Get local NMI */
	nanGetLocalNmi(prAdapter, aucOwnMac);

	/* Get peer NMI */
	for (u4Idx = 0; u4Idx < NAN_MAX_CONN_CFG; u4Idx++) {
		prPeerSchRec = nanSchedGetPeerSchRecord(prAdapter, u4Idx);

		if (prPeerSchRec && prPeerSchRec->fgActive) {
			COPY_MAC_ADDR(aucPeerMac, prPeerSchRec->aucNmiAddr);
			break;
		}
	}

	c->ucNanOui = NAN_ASCC_CMD_OUI;
	c->ucMajorVersion = 2;
	c->ucMinorVersion = 2;
	c->ucRequestId = 1;
	c->type = NAN_ASCC_PACKET_REQUEST;

	c->u2Length = sizeof(struct IE_NAN_ASCC_CMD) - ASCC_CMD_HDR_LEN;
	c->ucRequestId = 1;
	c->scheduling_method = NAN_SCHEDULE_METHOD_FRAMEWORK_SUGGESTED_FW;
	for (i = 0; i < MAC_ADDR_LEN; i++) {
		if (aucOwnMac[i] == aucPeerMac[i])
			continue;

		if (aucOwnMac[i] < aucPeerMac[i]) { /* local < peer */
			COPY_MAC_ADDR(c->aucSrcNMIAddr, aucOwnMac);
			COPY_MAC_ADDR(c->aucDestNMIAddr, aucPeerMac);
		} else { /* peer < local */
			COPY_MAC_ADDR(c->aucSrcNMIAddr, aucPeerMac);
			COPY_MAC_ADDR(c->aucDestNMIAddr, aucOwnMac);
		}
	}
	c->data_transmission_start_timing = 0;
	c->band_preference = NAN_SCHEDULE_BAND_PREF_5G;

	if (kalStrStr(pcCommand, "PurePs1")) { /* Enter PS */
		DBGLOG(NAN, DEBUG, "Entering PS");
		c->u4Category = 0;

		c->usage = NAN_SCHEDULE_USAGE_ASCC_PS_FR;
		c->schedule_confirm_handshake_required = 1;
		c->ndp_idle_timer_paused = 1;

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_enable(prDw, CATEGORY_DW_2G, FALSE);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_enable(prDw, CATEGORY_DW_5G, FALSE);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);
	} else if (kalStrStr(pcCommand, "PurePs0")) { /* Stop PS */
		DBGLOG(NAN, DEBUG, "Terminating PS");

		c->usage = NAN_SCHEDULE_USAGE_FR; /* The all-in-one FR usage */

		c->schedule_confirm_handshake_required = 1;
		c->ndp_idle_timer_paused = 0;
	} else if (kalStrStr(pcCommand, "ApNanPs1")) { /* Enter PS w/ APNAN */
		DBGLOG(NAN, DEBUG, "Entering AP NAN PS");
		c->u4Category = 0;

		c->usage = NAN_SCHEDULE_USAGE_APNAN_PS_FR;
		c->schedule_confirm_handshake_required = 1;
		c->ndp_idle_timer_paused = 1;

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_enable(prDw, CATEGORY_DW_2G, FALSE);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);

		prDw = (struct IE_NAN_ASCC_DW *)&c->aucEntry[offset];
		offset += set_dw_enable(prDw, CATEGORY_DW_5G, FALSE);
		c->u4Category |= BIT(prDw->schedule_category);
		c->u2Length += sizeof(*prDw);
	} else if (kalStrStr(pcCommand, "ApNanPs0")) { /* Stop PS w/ APNAN */
		DBGLOG(NAN, DEBUG, "Terminating AP NAN PS");

		c->usage = NAN_SCHEDULE_USAGE_FR; /* The all-in-one FR usage */

		c->schedule_confirm_handshake_required = 1;
		c->ndp_idle_timer_paused = 0;
	}

	extCmd.fwHeader.msgLen = ASCC_CMD_SIZE(c);

	kalIoctl(prAdapter->prGlueInfo, wlanoidNANExtCmd,
			    &extCmd, sizeof(extCmd), &u4BufLen);
	return 0;
}

#ifdef FR_SEND_CONFIRM
/**
 * Call on
 * 1. If the peer acked the sending SDF...
 * 2. NAN_FR_PACKET_CONFIRM and NAN_FR_RESPONSE_SUCCESS
 */
uint32_t nanIndicateActiveFrConfirm(struct ADAPTER *prAdapter,
				uint8_t ucRequestId,
				enum NAN_FR_PACKET_TYPE type,
				enum NAN_FR_PACKET_SUBTYPE subtype)
{
	uint8_t buf[NAN_MAX_EXT_DATA_SIZE];
	struct IE_NAN_FR_EVENT *prResponse;
	uint32_t rStatus = WLAN_STATUS_SUCCESS;
	uint16_t *pu2Length;

	DBGLOG(NAN, DEBUG, "request=%u type=%u subtype=%u\n",
	       ucRequestId, type, subtype);

	/* Get a buffer to fill response */
	prResponse = (struct IE_NAN_FR_EVENT *)buf;

	prResponse->ucNanOui = NAN_FR_EVT_OUI;
	prResponse->u2Length =
		sizeof(struct IE_NAN_FR_EVENT) - FR_EVENT_HDR_LEN;
	DBGLOG(NAN, TRACE, "u2Length = %u (%zu-%lu)\n",
	       prResponse->u2Length,
	       sizeof(struct IE_NAN_FR_EVENT), FR_EVENT_HDR_LEN);
	/* Larger than allocated buffer size */
	if (EXT_MSG_SIZE(prResponse) > NAN_MAX_EXT_DATA_SIZE) {
		rStatus = WLAN_STATUS_FAILURE;
		goto done;
	}

	prResponse->ucMajorVersion = 2;
	prResponse->ucMinorVersion = 2;

	prResponse->ucRequestId = ucRequestId;
	prResponse->type = type;
	prResponse->subtype = subtype;
	prResponse->ucNumDev = 0;
	pu2Length = &prResponse->u2Length;

	/* log to verify the result */
	dumpFrResponse(prResponse);

	/* TODO: Confirm the result */
	/* 0 3b 17 00 02 01 01 12 26 02 2a 76 5b 7a 1b 09 00 00 00 00 00 06 00
	 * 00 00 95 00 05 00 03 00
	 */

	/* Reuse the buffer from passed in from HAL */
	DBGLOG(NAN, DEBUG, "Copy %zu bytes\n", EXT_MSG_SIZE(prResponse));

	nanExtSendIndication(prAdapter, prResponse, EXT_MSG_SIZE(prResponse));

done:
	return rStatus;
}
#endif

uint32_t nanExtFrGetVendorAttr(struct ADAPTER *prAdapter,
			       uint8_t **ppucVendorAttr,
			       uint32_t *pu4VendorAttrLength)
{
	/* TODO: Need to append VSIE byte string */
	__KAL_ATTRIB_PACKED_FRONT__
	struct _NAN_ATTR_VSIE_SPECIFIC_T {
		uint8_t aucValue[8];
	} __KAL_ATTRIB_PACKED__;
	uint8_t aucSsOui[] = {0x00, 0x00, 0xF0};
	struct _NAN_ATTR_VENDOR_SPECIFIC_T *prAttrVendor;
	struct _NAN_ATTR_VSIE_SPECIFIC_T *prVsie;
	uint8_t *pucPos;
	uint8_t *pucNanIEBuffer = nanGetNanIEBuffer();

	prAttrVendor =
		(struct _NAN_ATTR_VENDOR_SPECIFIC_T *)
		pucNanIEBuffer;
	kalMemZero(pucNanIEBuffer, NAN_IE_BUF_MAX_SIZE);

	prAttrVendor->ucAttrId = NAN_ATTR_ID_VENDOR_SPECIFIC;

	prAttrVendor->u2Length = 14;

	kalMemCopy(prAttrVendor->aucOui, aucSsOui, VENDOR_OUI_LEN);

	prAttrVendor->ucVendorSpecificOuiType = 0x33;

	prAttrVendor->u2SubAttrLength = 8;

	pucPos = prAttrVendor->aucVendorSpecificOuiData;

	prVsie = (struct _NAN_ATTR_VSIE_SPECIFIC_T *)pucPos;

	kalMemZero(prVsie, sizeof(struct _NAN_ATTR_VSIE_SPECIFIC_T));

#if (CFG_SUPPORT_802_11AX == 1)
	prVsie->aucValue[0] = 0x1; /* FR byte string */
#endif

	pucPos += sizeof(struct _NAN_ATTR_VSIE_SPECIFIC_T);

	if (ppucVendorAttr)
		*ppucVendorAttr = pucNanIEBuffer;
	if (pu4VendorAttrLength)
		*pu4VendorAttrLength = (pucPos - pucNanIEBuffer);

	DBGDUMP_HEX(NAN, DEBUG, "SS FR VSIE",
		    pucNanIEBuffer, (pucPos - pucNanIEBuffer));

	return WLAN_STATUS_SUCCESS;
}

struct _APPEND_FR_ATTR_ENTRY_T {
	/* refer to Table.33 in NAN Tech.Spec v2.0 */
	uint8_t u8AttrID;

	/* NULL stands for fixed length */
	uint16_t(*pfnCalculateVariableAttrLen)
	(struct ADAPTER *ad);

	/* attribute appending */
	void(*pfnAppendAttr)
	(struct ADAPTER *ad,
	struct MSDU_INFO *prMsduInfo);
};

uint16_t
nanFrVendorAttrLength(struct ADAPTER *prAdapter)
{
	uint8_t *pucVendorAttr = NULL;
	uint32_t u4VendorAttrLength = 0;

	nanExtFrGetVendorAttr(prAdapter,
		&pucVendorAttr,
		&u4VendorAttrLength);

	return u4VendorAttrLength;
}

void
nanFrVendorAttrAppend(struct ADAPTER *prAdapter,
			      struct MSDU_INFO *prMsduInfo)
{
	uint8_t *pucVendorAttr = NULL;
	uint32_t u4VendorAttrLength = 0;

	nanExtFrGetVendorAttr(prAdapter, &pucVendorAttr, &u4VendorAttrLength);

	if ((pucVendorAttr != NULL) && (u4VendorAttrLength != 0)) {
		kalMemCopy(((uint8_t *)prMsduInfo->prPacket) +
				   prMsduInfo->u2FrameLength,
			   pucVendorAttr, u4VendorAttrLength);
		prMsduInfo->u2FrameLength += u4VendorAttrLength;
	}
}

/**
 * A buffer to hold temp FR confirm message to be indicated after TX Done
 * Save content by nanComposeASCCResponse
 * Send to framework in nanFrTxDone()
 */
uint8_t aucFrConfirm[sizeof(struct IE_NAN_ASCC_EVENT) +
		     sizeof(struct IE_NAN_ASCC_DW) * 2];

uint32_t nanFrTxDone(struct ADAPTER *prAdapter,
		struct MSDU_INFO *prMsduInfo,
		enum ENUM_TX_RESULT_CODE rTxDoneStatus)
{
	DBGLOG(NAN, INFO, "Enter, Status:0x%x\n", rTxDoneStatus);

	if (!prAdapter || !prMsduInfo)
		goto exit;

	if (rTxDoneStatus == WLAN_STATUS_SUCCESS) {
		/* same as response to command, only set CONFIRM */
		struct IE_NAN_ASCC_CMD *cnf =
			(struct IE_NAN_ASCC_CMD *)aucFrConfirm;

		if (cnf->ucNanOui == NAN_ASCC_CMD_OUI) {
			cnf->type = NAN_ASCC_PACKET_CONFIRM;
			DBGDUMP_HEX(NAN, DEBUG, "NAN follow-up for FR confirm",
				    cnf, EXT_MSG_SIZE(cnf));
			nanExtSendIndication(prAdapter, cnf, EXT_MSG_SIZE(cnf));
		}
		kalMemZero(aucFrConfirm, sizeof(aucFrConfirm));

#ifdef FR_SEND_CONFIRM
		/* TODO: Check the format for confirm */
		nanIndicateActiveFrConfirm(prAdapter,
			0xFF,
			NAN_FR_PACKET_CONFIRM,
			NAN_FR_RESPONSE_SUCCESS);
#endif
	}

exit:
	return 0;
}

uint32_t
nanFrSendSDF(struct ADAPTER *prAdapter,
		struct MSDU_INFO *prMsduInfo,
		uint16_t u2FrameLength,
		PFN_TX_DONE_HANDLER pfTxDoneHandler,
		struct STA_RECORD *prSelectStaRec)
{
	/* 4 <3> Update information of MSDU_INFO_T */
	TX_SET_MMPDU(prAdapter, prMsduInfo,
	       prSelectStaRec ? prSelectStaRec->ucBssIndex :
	       nanGetSpecificBssInfo(prAdapter, NAN_BSS_INDEX_MAIN)->ucBssIndex,
	       prSelectStaRec ? prSelectStaRec->ucIndex :
	       STA_REC_INDEX_NOT_FOUND,
	       OFFSET_OF(struct _NAN_ACTION_FRAME_T, ucCategory),
	       u2FrameLength, pfTxDoneHandler, MSDU_RATE_MODE_AUTO);

	prMsduInfo->ucTxToNafQueFlag = TRUE;

	if (prSelectStaRec) {
		DBGLOG(NAN, INFO, "NoPmf=%u, ApplyPmf=%u\n",
		       prAdapter->rWifiVar.fgNoPmf,
		       prSelectStaRec->rPmfCfg.fgApplyPmf);
	} else {
		DBGLOG(NAN, INFO, "NoPmf=%u\n", prAdapter->rWifiVar.fgNoPmf);
	}

	if (!prAdapter->rWifiVar.fgNoPmf && (prSelectStaRec != NULL) &&
			(prSelectStaRec->rPmfCfg.fgApplyPmf == TRUE)) {
		struct _NAN_ACTION_FRAME_T *prNAF = NULL;

		prNAF = (struct _NAN_ACTION_FRAME_T *)prMsduInfo->prPacket;
		nicTxConfigPktOption(prMsduInfo,
				     MSDU_OPT_PROTECTED_FRAME, TRUE);
		DBGLOG(NAN, INFO, "Tx PMF, OUItype:%u, OUISubtype:%u\n",
		       prNAF->ucOUItype, prNAF->ucOUISubtype);
	}

	nicTxSetPktLifeTime(prAdapter, prMsduInfo, 0);
	nicTxSetPktRetryLimit(prMsduInfo, SDF_TX_RETRY_COUNT_LIMIT*10);

	/* 4 <6> Enqueue the frame to send this SDF frame. */
	nicTxEnqueueMsdu(prAdapter, prMsduInfo);

	return WLAN_STATUS_SUCCESS;
}


uint32_t
nanExtFrSendFollowup(struct ADAPTER *prAdapter, uint8_t *pucPeerAddr)
{
#ifdef FR_SEND_SDF_SER_RESOVED
	static const struct _APPEND_FR_ATTR_ENTRY_T txFrAttributeTable[] = {
		/* ATTR-ID     fp for calc-var-len     fp for attr appending */
		{ NAN_ATTR_ID_VENDOR_SPECIFIC, nanFrVendorAttrLength,
		  nanFrVendorAttrAppend },
	};

	size_t i = 0;
	size_t szEstimatedFrameLen = 0;
	struct MSDU_INFO *prMsduInfo = NULL;
	uint8_t *pucLocalAddr = NULL;
	struct STA_RECORD *prStaRec = NULL;

	szEstimatedFrameLen =
		OFFSET_OF(struct _NAN_SDF_FRAME_T, aucInfoContent);

	prStaRec = cnmGetStaRecByAddress(prAdapter, ANY_BSS_INDEX, pucPeerAddr);
	DBGLOG(NAN, INFO, "peer=%02x:%02x:%02x:%02x:%02x:%02x prStaRec=%p\n",
	       pucPeerAddr[0], pucPeerAddr[1], pucPeerAddr[2],
	       pucPeerAddr[3], pucPeerAddr[4], pucPeerAddr[5], prStaRec);

	/* estimate total length of NAN attributes */
	for (i = 0; i < ARRAY_SIZE(txFrAttributeTable); i++) {
		if (!txFrAttributeTable[i].pfnCalculateVariableAttrLen)
			continue;

		szEstimatedFrameLen +=
			txFrAttributeTable[i].pfnCalculateVariableAttrLen(
								  prAdapter);
	}

	/* allocate MSDU_INFO_T */
	prMsduInfo = cnmMgtPktAlloc(prAdapter, szEstimatedFrameLen);
	if (prMsduInfo == NULL) {
		DBGLOG(NAN, WARN,
			"packet allocation failure\n");
		return WLAN_STATUS_RESOURCES;
	}

	kalMemZero(prMsduInfo->prPacket, szEstimatedFrameLen);

	pucLocalAddr = prAdapter->rDataPathInfo.aucLocalNMIAddr;

	nanDiscComposeNAFHeader(prAdapter, prMsduInfo,
			NAN_ACTION_DATA_PATH_REQUEST,
			pucLocalAddr, pucPeerAddr);

	DBGLOG(NAN, INFO, "frame_len=%u\n", prMsduInfo->u2FrameLength);

	/* fill NAN attributes */
	for (i = 0; i < ARRAY_SIZE(txFrAttributeTable); i++) {
		if (!txFrAttributeTable[i].pfnCalculateVariableAttrLen)
			continue;
		if (txFrAttributeTable[i].pfnCalculateVariableAttrLen(
				prAdapter) == 0)
			continue;

		if (txFrAttributeTable[i].pfnAppendAttr)
			txFrAttributeTable[i].pfnAppendAttr(prAdapter,
							    prMsduInfo);
	}

	DBGLOG(NAN, INFO, "FrameLength=%u\n", prMsduInfo->u2FrameLength);
	DBGDUMP_HEX(NAN, DEBUG, "NAN follow-up",
		    prMsduInfo->prPacket, prMsduInfo->u2FrameLength);

	return nanFrSendSDF(prAdapter, prMsduInfo, prMsduInfo->u2FrameLength,
			    nanFrTxDone, prStaRec);
#endif
	return WLAN_STATUS_SUCCESS;
}
#endif
