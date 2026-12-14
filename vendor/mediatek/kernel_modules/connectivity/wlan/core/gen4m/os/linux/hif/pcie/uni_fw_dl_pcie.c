// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   uni_fw_dl.c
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
#include "uni_fw_dl_pcie.h"
#include "uni_fw_dl_shm_ops.h"
#include "doorbell.h"

/*******************************************************************************
 *                              C O N S T A N T S
 *******************************************************************************
 */
#define MAX_MSG_TRIGGER_IDX		0xFFFF
#define MAX_NOTIF_TRIGGER_IDX		0xFFFF
#if (CFG_MTK_FPGA_PLATFORM != 0)
#define MSG_TIMEOUT_MS			(1000 * 5) /* ms */
#define SLOT_TIMEOUT_MS			(1000 * 30) /* ms */
#else
#define MSG_TIMEOUT_MS			(100 * 1) /* ms */
#define SLOT_TIMEOUT_MS			(1000 * 1) /* ms */
#endif /* CFG_MTK_FPGA_PLATFORM */
#if defined(CFG_UNI_FWDL_SLOT_NUM)
#define DEFAULT_SLOT_NUM		(CFG_UNI_FWDL_SLOT_NUM)
#else
#define DEFAULT_SLOT_NUM		(512)
#endif
#if defined(CFG_UNI_FWDL_SLOT_NUM)
#define DEFAULT_SLOT_SIZE		(CFG_UNI_FWDL_SLOT_SIZE)
#else
#define DEFAULT_SLOT_SIZE		(2 * 1024)
#endif
#define MIN_SLOT_NUM			(2)

#define INC_MSG_TRIGGER_IDX(__idx) \
	((__idx) = ((__idx) + 1) % MAX_MSG_TRIGGER_IDX)

#define INC_SLOT_RDY_IDX(__idx, __max_cnt) \
	((__idx) = ((__idx) + 1) % (__max_cnt))

#define IS_SLOT_RING_BUFF_FULL(__rdy_idx, __done_idx, __max_num) \
	((((__rdy_idx) + 1) % (__max_num)) == (__done_idx))

#define IS_SLOT_RING_BUFF_EMPTY(__rdy_idx, __done_idx, __max_num) \
	((__rdy_idx) == (__done_idx))

/*******************************************************************************
 *                            P U B L I C   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                           P R I V A T E   D A T A
 *******************************************************************************
 */

/*******************************************************************************
 *                              F U N C T I O N S
 *******************************************************************************
 */
static u_int8_t
uniFwdlPcieWaitMsgDone(struct ADAPTER *prAdapter,
		       struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx,
		       uint32_t u4TimeoutMs)
{
	uint32_t u4Time = kalGetTimeTick();
	u_int8_t fgDone = FALSE;

	do {
		if (prUniFwdlPcieCtx->u2MsgTriggerIdx ==
		    prUniFwdlPcieCtx->u2MsgDoneIdx) {
			fgDone = TRUE;
			break;
		}

		if (CHECK_FOR_TIMEOUT(kalGetTimeTick(), u4Time,
				      MSEC_TO_SYSTIME(u4TimeoutMs))) {
			DBGLOG(UNI_FWDL, ERROR,
				"TIMEOUT, trigger_idx=%u done_idx=%u\n",
				prUniFwdlPcieCtx->u2MsgTriggerIdx,
				prUniFwdlPcieCtx->u2MsgDoneIdx);
			uniFwdlShmDump(prAdapter, &prUniFwdlPcieCtx->rShmCtx);
			break;
		}

		kalMsleep(10);
	} while (TRUE);

	return fgDone;
}

static u_int8_t
uniFwdlPcieWaitSlotNonFull(struct ADAPTER *prAdapter,
			   struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx,
			   uint32_t u4TimeoutMs)
{
	struct SLOT_TABLE *prSlotTable = &prUniFwdlPcieCtx->rSlotTable;
	uint32_t u4Time = kalGetTimeTick();
	u_int8_t fgNonFull = FALSE;

	do {
		if (!IS_SLOT_RING_BUFF_FULL(prSlotTable->u4SlotRdyIdx,
					    prSlotTable->u4SlotDoneIdx,
					    prSlotTable->u4SlotNum)) {
			fgNonFull = TRUE;
			break;
		}

		if (CHECK_FOR_TIMEOUT(kalGetTimeTick(), u4Time,
				      MSEC_TO_SYSTIME(u4TimeoutMs))) {
			DBGLOG(UNI_FWDL, ERROR,
				"TIMEOUT, rdy_idx=%u done_idx=%u num=%u\n",
				prSlotTable->u4SlotRdyIdx,
				prSlotTable->u4SlotDoneIdx,
				prSlotTable->u4SlotNum);
			break;
		}

		kalMsleep(10);
	} while (TRUE);

	return fgNonFull;
}

static u_int8_t
uniFwdlPcieWaitSlotEmpty(struct ADAPTER *prAdapter,
			 struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx,
			 uint32_t u4TimeoutMs)
{
	struct SLOT_TABLE *prSlotTable = &prUniFwdlPcieCtx->rSlotTable;
	uint32_t u4Time = kalGetTimeTick();
	u_int8_t fgEmpty = FALSE;

	do {
		if (IS_SLOT_RING_BUFF_EMPTY(prSlotTable->u4SlotRdyIdx,
					    prSlotTable->u4SlotDoneIdx,
					    prSlotTable->u4SlotNum)) {
			fgEmpty = TRUE;
			break;
		}

		if (CHECK_FOR_TIMEOUT(kalGetTimeTick(), u4Time,
				      MSEC_TO_SYSTIME(u4TimeoutMs))) {
			DBGLOG(UNI_FWDL, ERROR,
				"TIMEOUT, rdy_idx=%u done_idx=%u num=%u\n",
				prSlotTable->u4SlotRdyIdx,
				prSlotTable->u4SlotDoneIdx,
				prSlotTable->u4SlotNum);
			break;
		}

		kalMsleep(10);
	} while (TRUE);

	return fgEmpty;
}

static u_int8_t
uniFwdlPcieWaitCommState(struct ADAPTER *prAdapter,
			 struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx,
			 enum UNI_FWDL_COMM_STATE eTargetState,
			 uint32_t u4TimeoutMs)
{
	uint32_t u4CurrCommState = 0, u4Time = kalGetTimeTick();
	u_int8_t fgDone = FALSE;

	do {
		uniFwdlShmRdCommState(&prUniFwdlPcieCtx->rShmCtx,
				      &u4CurrCommState);
		if (eTargetState ==
		    (enum UNI_FWDL_COMM_STATE)u4CurrCommState) {
			fgDone = TRUE;
			break;
		}

		if (CHECK_FOR_TIMEOUT(kalGetTimeTick(), u4Time,
				      MSEC_TO_SYSTIME(u4TimeoutMs))) {
			DBGLOG(UNI_FWDL, ERROR,
				"TIMEOUT(%u) target=%u current=%u\n",
				u4TimeoutMs, eTargetState, u4CurrCommState);
			break;
		}

		kalMsleep(10);
	} while (TRUE);

	return fgDone;
}

static u_int8_t
uniFwdlPcieWaitNotif(struct ADAPTER *prAdapter,
		     struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx,
		     uint16_t u2ExpectNotifId,
		     uint32_t u4TimeoutMs)
{
	uint32_t u4Time = kalGetTimeTick();
	u_int8_t fgDone = FALSE;

	do {
		if (prUniFwdlPcieCtx->u2LastNotifId == u2ExpectNotifId) {
			fgDone = TRUE;
			break;
		}

		if (CHECK_FOR_TIMEOUT(kalGetTimeTick(), u4Time,
				      MSEC_TO_SYSTIME(u4TimeoutMs))) {
			DBGLOG(UNI_FWDL, ERROR,
				"TIMEOUT(%u) expect=%u last=%u\n",
				u4TimeoutMs,
				u2ExpectNotifId,
				prUniFwdlPcieCtx->u2LastNotifId);
			break;
		}

		kalMsleep(10);
	} while (TRUE);

	return fgDone;
}

static void
uniFwdlPcieTriggerWfFwdlDoorbell(struct ADAPTER *prAdapter,
				 struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx,
				 enum DOORBELL_TYPE eType)
{
	uint32_t u4StartTime, u4Now, u4Timeout;

	if (eType == DOORBELL_TYPE_SLOT)
		goto trigger;

	u4StartTime = kalGetTimeTick();
	u4Timeout = MSEC_TO_SYSTIME(prUniFwdlPcieCtx->u4MinDoorbellTime);

	if (prUniFwdlPcieCtx->fg1stDoorbellTriggered == FALSE) {
		prUniFwdlPcieCtx->fg1stDoorbellTriggered = TRUE;
		goto record;
	}

	while (TRUE) {
		u4Now = kalGetTimeTick();

		if (CHECK_FOR_TIMEOUT(u4Now,
				      prUniFwdlPcieCtx->u4LastDoorbellTime,
				      u4Timeout))
			break;

		if (CHECK_FOR_TIMEOUT(u4Now, u4StartTime, u4Timeout))
			break;

		kalMdelay(1);
	}

record:
	prUniFwdlPcieCtx->u4LastDoorbellTime = kalGetTimeTick();

trigger:
	triggerWfFwdlDoorbell(prAdapter, eType);
}

static uint32_t uniFwdlPcieAllocDmaMem(struct UNI_FWLD_PCIE_CTX *prCtx,
				       struct GL_HIF_INFO *prHif,
				       struct HIF_MEM *prDmaMem,
				       uint32_t u4Size)
{
	struct HIF_MEM *prRsvMem = prCtx->prRsvMem;

	if (prRsvMem) {
		if (u4Size > prCtx->u4RsvMemRemainSize) {
			DBGLOG(UNI_FWDL, ERROR,
				"no available reserved memory, used=0x%x remain=0x%x total=0x%x size=0x%x\n",
				prCtx->u4RsvMemUsedSize,
				prCtx->u4RsvMemRemainSize,
				prCtx->u4RsvMemTotalSize,
				u4Size);
			return WLAN_STATUS_RESOURCES;
		}

		prDmaMem->va = prRsvMem->va + prCtx->u4RsvMemUsedSize;
		prDmaMem->pa = prRsvMem->pa + prCtx->u4RsvMemUsedSize;
		prDmaMem->alloc_size = u4Size;
		prCtx->u4RsvMemRemainSize -= u4Size;
		prCtx->u4RsvMemUsedSize += u4Size;
	} else {
		prDmaMem->va =
			KAL_DMA_ALLOC_COHERENT_FLAG(prHif->pdev,
						    u4Size,
						    &prDmaMem->pa,
						    GFP_KERNEL);
		if (!prDmaMem->va) {
			DBGLOG(UNI_FWDL, ERROR,
				"alloc dma memory failed, size=0x%x\n",
				u4Size);
			return WLAN_STATUS_RESOURCES;
		}

		prDmaMem->alloc_size = u4Size;
	}

	kalMemZero(prDmaMem->va, prDmaMem->alloc_size);

	return WLAN_STATUS_SUCCESS;
}

static void uniFwdlPcieFreeDmaMem(struct UNI_FWLD_PCIE_CTX *prCtx,
				       struct GL_HIF_INFO *prHif,
				       struct HIF_MEM *prDmaMem)
{
	struct HIF_MEM *prRsvMem = prCtx->prRsvMem;

	if (prRsvMem) {
		if (prCtx->u4RsvMemUsedSize >=  prDmaMem->alloc_size) {
			prCtx->u4RsvMemRemainSize += prDmaMem->alloc_size;
			prCtx->u4RsvMemUsedSize -= prDmaMem->alloc_size;
		} else {
			DBGLOG(UNI_FWDL, WARN,
				"free mem size 0x%x < used size 0x%x\n",
				prDmaMem->alloc_size,
				prCtx->u4RsvMemTotalSize);
		}
	} else {
		KAL_DMA_FREE_COHERENT(prHif->pdev,
				      prDmaMem->alloc_size,
				      prDmaMem->va,
				      prDmaMem->pa);
	}
}

static void uniFwdlPcieInitRsvMem(struct ADAPTER *prAdapter,
				   struct GL_HIF_INFO *prHif,
				   struct UNI_FWLD_PCIE_CTX *prCtx)
{
	struct mt66xx_chip_info *prChipInfo = prAdapter->chip_info;
	struct HIF_MEM_OPS *prMemOps = &prHif->rMemOps;
	struct HIF_MEM *prRsvMem;
	uint32_t u4Size;

	if (!prMemOps->getWifiMiscRsvEmi ||
	    !prMemOps->getWifiMiscRsvEmiSize)
		return;

	prRsvMem = prMemOps->getWifiMiscRsvEmi(prChipInfo,
		WIFI_MISC_MEM_BLOCK_UNI_FWDL);
	if (!prRsvMem || !prRsvMem->va)
		return;

	u4Size = prMemOps->getWifiMiscRsvEmiSize(prChipInfo,
		WIFI_MISC_MEM_BLOCK_UNI_FWDL);
	if (u4Size == 0)
		return;

	prCtx->prRsvMem = prRsvMem;
	prCtx->u4RsvMemUsedSize = 0;
	prCtx->u4RsvMemRemainSize = u4Size;
	prCtx->u4RsvMemTotalSize = u4Size;

	DBGLOG(UNI_FWDL, INFO,
		"Use rsv mem, size=0x%x\n",
		prCtx->u4RsvMemTotalSize);
}

static void uniFwdlPcieDeInitRsvMem(struct UNI_FWLD_PCIE_CTX *prCtx)
{
	if (!prCtx->prRsvMem)
		return;

	if (prCtx->u4RsvMemUsedSize > 0)
		DBGLOG(UNI_FWDL, WARN,
			"rsv mem NOT freed, size=0x%x\n",
			prCtx->u4RsvMemUsedSize);

	prCtx->prRsvMem = NULL;
	prCtx->u4RsvMemUsedSize = 0;
	prCtx->u4RsvMemRemainSize = 0;
	prCtx->u4RsvMemTotalSize = 0;
}

static struct SLOT_ENTRY *uniFwdlPcieAllocSlot(struct UNI_FWLD_PCIE_CTX *prCtx,
					       struct GL_HIF_INFO *prHif,
					       uint32_t u4SlotSize)
{
	struct SLOT_ENTRY *prEntry;

	prEntry = (struct SLOT_ENTRY *)
		kalMemZAlloc(sizeof(*prEntry), VIR_MEM_TYPE);
	if (!prEntry) {
		DBGLOG(UNI_FWDL, WARN,
			"Alloc entry failed, size=0x%x\n",
			sizeof(*prEntry));
		return NULL;
	}

	if (uniFwdlPcieAllocDmaMem(prCtx, prHif, &prEntry->rDmaMem,
				   u4SlotSize) != WLAN_STATUS_SUCCESS) {
		kalMemFree(prEntry, VIR_MEM_TYPE, sizeof(*prEntry));
		return NULL;
	}

	return prEntry;
}

static void uniFwdlPcieFreeSlot(struct UNI_FWLD_PCIE_CTX *prCtx,
				struct GL_HIF_INFO *prHif,
				struct SLOT_ENTRY *prEntry)
{
	if (!prEntry)
		return;

	uniFwdlPcieFreeDmaMem(prCtx, prHif, &prEntry->rDmaMem);
	kalMemFree(prEntry, VIR_MEM_TYPE, sizeof(*prEntry));
}

static void uniFwdlPcieFreeSlots(struct UNI_FWLD_PCIE_CTX *prCtx,
				 struct GL_HIF_INFO *prHif,
				 struct LINK *prSlotList)
{
	struct SLOT_ENTRY *prEntry, *prNextEntry;

	LINK_FOR_EACH_ENTRY_SAFE(prEntry, prNextEntry, prSlotList,
				 rLinkEntry, struct SLOT_ENTRY) {
		LINK_REMOVE_KNOWN_ENTRY(prSlotList,
					&(prEntry->rLinkEntry));
		uniFwdlPcieFreeSlot(prCtx, prHif, prEntry);
	}
}

static uint32_t uniFwdlPcieAllocSlots(struct UNI_FWLD_PCIE_CTX *prCtx,
				      struct GL_HIF_INFO *prHif,
				      struct LINK *prSlotList,
				      uint32_t u4FwSize,
				      uint32_t u4MaxSlotNum,
				      u_int8_t *pfgSlotDlMode)
{
	struct SLOT_ENTRY *prEntry;
	uint32_t u4Idx = 0;

	/* Non-ACK mode */
	if (*pfgSlotDlMode == FALSE) {
		prEntry = uniFwdlPcieAllocSlot(prCtx, prHif,
					       ALIGN_4(u4FwSize));
		if (prEntry) {
			LINK_INSERT_TAIL(prSlotList, &prEntry->rLinkEntry);

			return WLAN_STATUS_SUCCESS;
		}

		DBGLOG(UNI_FWDL, INFO,
			"Fallback to slot DL mode\n");
		*pfgSlotDlMode = TRUE;
	}

	/* ACK mode */
	for (u4Idx = 0; u4Idx < u4MaxSlotNum; u4Idx++) {
		prEntry = uniFwdlPcieAllocSlot(prCtx, prHif,
					       DEFAULT_SLOT_SIZE);
		if (!prEntry)
			break;

		LINK_INSERT_TAIL(prSlotList, &prEntry->rLinkEntry);
	}

	if (prSlotList->u4NumElem < MIN_SLOT_NUM) {
		DBGLOG(UNI_FWDL, ERROR,
			"Alloc slot num(%u) < min required num(%u)\n",
			prSlotList->u4NumElem, MIN_SLOT_NUM);
		uniFwdlPcieFreeSlots(prCtx, prHif, prSlotList);
		return WLAN_STATUS_FAILURE;
	}

	return WLAN_STATUS_SUCCESS;
}

static uint32_t
uniFwdlPcieAllocSlotTable(struct UNI_FWLD_PCIE_CTX *prCtx,
			  struct GL_HIF_INFO *prHif,
			  struct LINK *prSlotList)
{
	struct SLOT_TABLE *prSlotTable = &prCtx->rSlotTable;
	struct SLOT_ENTRY *prEntry;
	uint32_t u4Idx = 0, u4Size, u4Status;

	u4Size = prSlotList->u4NumElem * sizeof(uint64_t);
	if (uniFwdlPcieAllocDmaMem(prCtx, prHif, &prSlotTable->rDmaMem,
				   u4Size) != WLAN_STATUS_SUCCESS) {
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	u4Size = prSlotList->u4NumElem * sizeof(struct SLOT_ENTRY *);
	prSlotTable->prSlotEntries = (struct SLOT_ENTRY **)
		kalMemZAlloc(u4Size,
			     VIR_MEM_TYPE);
	if (!prSlotTable->prSlotEntries) {
		DBGLOG(UNI_FWDL, ERROR,
			"Alloc prSlotEntries failed, size=0x%x\n",
			u4Size);
		u4Status = WLAN_STATUS_FAILURE;
		goto free_dma_mem;
	}

	LINK_FOR_EACH_ENTRY(prEntry, prSlotList, rLinkEntry,
			    struct SLOT_ENTRY) {
		uint8_t *prAllocVa;
		uint64_t u8Addr;

		prSlotTable->prSlotEntries[u4Idx] = prEntry;

		u8Addr = (uint64_t)prEntry->rDmaMem.pa;
		prAllocVa = (uint8_t *)prSlotTable->rDmaMem.va +
			(u4Idx * sizeof(uint64_t));
		kalMemCopyToIo(prAllocVa, &u8Addr, sizeof(u8Addr));

		u4Idx++;
		prSlotTable->u4SlotNum++;
	}

	u4Status = WLAN_STATUS_SUCCESS;

	goto exit;

free_dma_mem:
	uniFwdlPcieFreeDmaMem(prCtx, prHif, &prSlotTable->rDmaMem);

exit:
	return u4Status;
}

static void
uniFwdlPcieFreeSlotTable(struct UNI_FWLD_PCIE_CTX *prCtx,
			 struct GL_HIF_INFO *prHif)
{
	struct SLOT_TABLE *prSlotTable = &prCtx->rSlotTable;

	kalMemFree(prSlotTable->prSlotEntries, VIR_MEM_TYPE,
		   prSlotTable->u4SlotNum * sizeof(struct SLOT_ENTRY *));

	uniFwdlPcieFreeDmaMem(prCtx, prHif, &prSlotTable->rDmaMem);
}

uint32_t uniFwdlPcieInit(struct ADAPTER *prAdapter,
			 UNI_FWDL_NOTIF_CB pfnNotifCb,
			 uint32_t u4FwSize)
{
	struct mt66xx_chip_info *prChipInfo = prAdapter->chip_info;
	struct UNI_FWDL_CTX *prUniFwdlCtx = prAdapter->prUniFwdlCtx;
	struct GL_HIF_INFO *prHif = &prAdapter->prGlueInfo->rHifInfo;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx = NULL;
	struct UNI_FWLD_SHM_CTX *prShmCtx;
	struct LINK rSlotList;
	struct HIF_MEM *prRwRsvMem, *prRoRsvMem;
	uint32_t u4RwRsvMemSz, u4RoRsvMemSz;
	uint32_t u4RwRsvMemUsedSz = 0, u4RoRsvMemUsedSz = 0;
	uint32_t u4SyncInfo = prUniFwdlCtx->u4SyncInfo;
	uint32_t u4Status = WLAN_STATUS_FAILURE;
	u_int8_t fgSlotDlMode;

	KAL_SPIN_LOCK_DECLARATION();

	prUniFwdlPcieCtx = (struct UNI_FWLD_PCIE_CTX *)
		kalMemZAlloc(sizeof(*prUniFwdlPcieCtx), VIR_MEM_TYPE);
	if (!prUniFwdlPcieCtx) {
		DBGLOG(UNI_FWDL, ERROR,
			"Alloc UNI_FWLD_PCIE_CTX failed, size=0x%x\n",
			sizeof(*prUniFwdlPcieCtx));
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	prUniFwdlPcieCtx->u4MinDoorbellTime =
		prAdapter->chip_info->uni_fwdl_info->u4MinDoorbellTime;
	prUniFwdlPcieCtx->u4LastDoorbellTime = kalGetTimeTick();
	prUniFwdlPcieCtx->u2LastNotifId = UNI_FWDL_NOTIF_ID_NUM;
	prUniFwdlPcieCtx->u4SyncInfo = u4SyncInfo;
	prUniFwdlPcieCtx->pfnNotifCb = pfnNotifCb;
	uniFwdlPcieInitRsvMem(prAdapter, prHif, prUniFwdlPcieCtx);

	prShmCtx = &prUniFwdlPcieCtx->rShmCtx;
	prRwRsvMem = prUniFwdlPcieCtx->prRsvMem;
	u4RwRsvMemSz = prUniFwdlPcieCtx->u4RsvMemRemainSize;
	prRoRsvMem = emi_mem_get_by_name(prChipInfo, WIFI_RO_MEM_UNI_FWDL);
	u4RoRsvMemSz = prRoRsvMem != NULL ? prRoRsvMem->alloc_size : 0;
	u4Status = uniFwdlShmInit(prAdapter, prShmCtx,
				  prRwRsvMem, u4RwRsvMemSz, &u4RwRsvMemUsedSz,
				  prRoRsvMem, u4RoRsvMemSz, &u4RoRsvMemUsedSz);
	if (u4Status != WLAN_STATUS_SUCCESS)
		goto free_ctx;
	prUniFwdlPcieCtx->u4RsvMemUsedSize += u4RwRsvMemUsedSz;
	prUniFwdlPcieCtx->u4RsvMemRemainSize -= u4RwRsvMemUsedSz;
	prUniFwdlPcieCtx->u4ShmUsedSize = u4RwRsvMemUsedSz;

	fgSlotDlMode = u4SyncInfo & BIT(UNI_FWDL_SYNC_INFO_SUPPORT_SLOT_DL) ?
		TRUE : FALSE;

	LINK_INITIALIZE(&rSlotList);
	u4Status = uniFwdlPcieAllocSlots(prUniFwdlPcieCtx, prHif, &rSlotList,
					 u4FwSize, DEFAULT_SLOT_NUM,
					 &fgSlotDlMode);
	if (u4Status != WLAN_STATUS_SUCCESS)
		goto deinit_shm;

	u4Status = uniFwdlPcieAllocSlotTable(prUniFwdlPcieCtx, prHif,
					     &rSlotList);
	if (u4Status != WLAN_STATUS_SUCCESS)
		goto free_slots;

	if (fgSlotDlMode)
		u4SyncInfo |= BIT(UNI_FWDL_SYNC_INFO_SUPPORT_SLOT_DL);
	if (prAdapter->chip_info && prAdapter->chip_info->bus_info) {
		struct pcie_msi_info *prMsiInfo;

		prMsiInfo = &prAdapter->chip_info->bus_info->pcie_msi_info;
		if (!prMsiInfo->fgMsiEnabled)
			u4SyncInfo |= BIT(UNI_FWDL_SYNC_INFO_PCIE_INTX);
	}

	/* re-sync agin */
	prUniFwdlPcieCtx->u4SyncInfo = u4SyncInfo;

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);
	prUniFwdlCtx->prHifCtx = (void *)prUniFwdlPcieCtx;
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	if (u4SyncInfo & BIT(UNI_FWDL_SYNC_INFO_SHM_EMI)) {
		struct UNI_FWDL_MSG_HOST_EMI_ADDR_UPDATE rMsg;

		kalMemZero(&rMsg, sizeof(rMsg));
		rMsg.u8RwShmAddr = (uint64_t)prShmCtx->rRwMem.pa;
		rMsg.u4RwShmSize = prShmCtx->rRwMem.alloc_size;
		rMsg.u8RoShmAddr = (uint64_t)prShmCtx->rRoMem.pa;
		rMsg.u4RoShmSize = prShmCtx->rRoMem.alloc_size;

		if (uniFwdlPcieSendMsg(prAdapter,
				       UNI_FWDL_HIF_DL_RADIO_TYPE_WF,
				       UNI_FWDL_MSG_ID_HOST_EMI_ADDR_UPDATE,
				       (uint8_t *)&rMsg,
				       sizeof(rMsg)) != WLAN_STATUS_SUCCESS) {
			u4Status = WLAN_STATUS_FAILURE;
			goto free_slot_table;
		}
	}

	u4Status = WLAN_STATUS_SUCCESS;

	goto exit;

free_slot_table:
	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);
	prUniFwdlCtx->prHifCtx = NULL;
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	uniFwdlPcieFreeSlotTable(prUniFwdlPcieCtx, prHif);

free_slots:
	uniFwdlPcieFreeSlots(prUniFwdlPcieCtx, prHif,
			     &rSlotList);

deinit_shm:
	uniFwdlShmDeInit(prAdapter, prShmCtx);

	prUniFwdlPcieCtx->u4RsvMemUsedSize -= u4RwRsvMemUsedSz;
	prUniFwdlPcieCtx->u4RsvMemRemainSize += u4RwRsvMemUsedSz;
	prUniFwdlPcieCtx->u4ShmUsedSize = 0;

free_ctx:
	uniFwdlPcieDeInitRsvMem(prUniFwdlPcieCtx);
	kalMemFree(prUniFwdlPcieCtx, VIR_MEM_TYPE,
		   sizeof(*prUniFwdlPcieCtx));

exit:
	DBGLOG(UNI_FWDL, INFO,
		"u4SyncInfo=0x%x u4Status=0x%x\n",
		u4SyncInfo, u4Status);
	return u4Status;
}

void uniFwdlPcieDeInit(struct ADAPTER *prAdapter)
{
	struct UNI_FWDL_CTX *prCtx = prAdapter->prUniFwdlCtx;
	struct GL_HIF_INFO *prHif = &prAdapter->prGlueInfo->rHifInfo;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx =
		(struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	struct SLOT_TABLE *prSlotTable = &prUniFwdlPcieCtx->rSlotTable;
	struct UNI_FWLD_SHM_CTX *prShmCtx = &prUniFwdlPcieCtx->rShmCtx;
	struct LINK rSlotList;
	uint32_t u4Idx;

	KAL_SPIN_LOCK_DECLARATION();

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);
	prCtx->prHifCtx = NULL;
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	prUniFwdlPcieCtx->pfnNotifCb = NULL;

	uniFwdlShmDeInit(prAdapter, prShmCtx);

	prUniFwdlPcieCtx->u4RsvMemUsedSize -=
		prUniFwdlPcieCtx->u4ShmUsedSize;
	prUniFwdlPcieCtx->u4RsvMemRemainSize +=
		prUniFwdlPcieCtx->u4ShmUsedSize;

	LINK_INITIALIZE(&rSlotList);
	for (u4Idx = 0; u4Idx < prSlotTable->u4SlotNum; u4Idx++) {
		struct SLOT_ENTRY *prEntry = prSlotTable->prSlotEntries[u4Idx];

		LINK_INSERT_TAIL(&rSlotList, &prEntry->rLinkEntry);
	}

	uniFwdlPcieFreeSlotTable(prUniFwdlPcieCtx, prHif);

	uniFwdlPcieFreeSlots(prUniFwdlPcieCtx, prHif, &rSlotList);

	uniFwdlPcieDeInitRsvMem(prUniFwdlPcieCtx);
	kalMemFree(prUniFwdlPcieCtx, VIR_MEM_TYPE, sizeof(*prUniFwdlPcieCtx));
}

void uniFwdlPcieDump(struct ADAPTER *prAdapter)
{
	struct UNI_FWDL_CTX *prCtx = prAdapter->prUniFwdlCtx;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx =
		(struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	struct UNI_FWLD_SHM_CTX *prShmCtx = &prUniFwdlPcieCtx->rShmCtx;

	uniFwdlShmDump(prAdapter, prShmCtx);
}

uint32_t uniFwdlPcieQueryHwInfo(struct ADAPTER *prAdapter, uint8_t *prBuff,
				uint32_t u4BuffSize)
{
	struct UNI_FWDL_CTX *prCtx = prAdapter->prUniFwdlCtx;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx =
		(struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	struct UNI_FWDL_NOTIF_HW_INFO *prInfo =
		(struct UNI_FWDL_NOTIF_HW_INFO *)prBuff;
	struct UNI_FWDL_NOTIF_HW_INFO_ENTRY *prEntry;
	uint32_t u4Value = 0, u4Size = 0;
	uint8_t ucIdx = 0;
	uint8_t *prPos = prBuff;

	if ((u4Size + sizeof(*prInfo)) > u4BuffSize)
		goto error;

	u4Size += sizeof(*prInfo);
	prPos = prBuff + u4Size;

	if ((u4Size + sizeof(*prEntry) + sizeof(u4Value)) > u4BuffSize)
		goto error;
	uniFwdlShmRdChipId(&prUniFwdlPcieCtx->rShmCtx, &u4Value);
	prEntry = (struct UNI_FWDL_NOTIF_HW_INFO_ENTRY *)prPos;
	prEntry->u2Tag = UNI_FWDL_NOTIF_HW_INFO_TAG_CHIP_ID;
	prEntry->u2Length = sizeof(u4Value);
	kalMemCopy(prEntry->aucData, &u4Value, sizeof(u4Value));
	u4Size += sizeof(*prEntry) + sizeof(u4Value);
	prPos = prBuff + u4Size;
	ucIdx++;

	if ((u4Size + sizeof(*prEntry) + sizeof(u4Value)) > u4BuffSize)
		goto error;
	uniFwdlShmRdHwVer(&prUniFwdlPcieCtx->rShmCtx, &u4Value);
	prEntry = (struct UNI_FWDL_NOTIF_HW_INFO_ENTRY *)prPos;
	prEntry->u2Tag = UNI_FWDL_NOTIF_HW_INFO_TAG_HW_VER;
	prEntry->u2Length = sizeof(u4Value);
	kalMemCopy(prEntry->aucData, &u4Value, sizeof(u4Value));
	u4Size += sizeof(*prEntry) + sizeof(u4Value);
	prPos = prBuff + u4Size;
	ucIdx++;

	if ((u4Size + sizeof(*prEntry) + sizeof(u4Value)) > u4BuffSize)
		goto error;
	uniFwdlShmRdFwVer(&prUniFwdlPcieCtx->rShmCtx, &u4Value);
	prEntry = (struct UNI_FWDL_NOTIF_HW_INFO_ENTRY *)prPos;
	prEntry->u2Tag = UNI_FWDL_NOTIF_HW_INFO_TAG_FW_VER;
	prEntry->u2Length = sizeof(u4Value);
	kalMemCopy(prEntry->aucData, &u4Value, sizeof(u4Value));
	u4Size += sizeof(*prEntry) + sizeof(u4Value);
	prPos = prBuff + u4Size;
	ucIdx++;

	prInfo->u4EntriesNum = ucIdx;

	if (prUniFwdlPcieCtx->pfnNotifCb)
		prUniFwdlPcieCtx->pfnNotifCb(prAdapter,
					     UNI_FWDL_NOTIF_ID_QUERY_HW_INFO,
					     prInfo,
					     u4Size);

	return WLAN_STATUS_SUCCESS;

error:
	return WLAN_STATUS_FAILURE;
}

uint32_t uniFwdlPcieStartDl(struct ADAPTER *prAdapter,
			    struct START_DL_PARAMS *prParams)
{
	return uniFwdlPcieSendMsg(prAdapter, prParams->eRadio,
				  UNI_FWDL_MSG_ID_START_DL,
				  (uint8_t *)prParams, sizeof(*prParams));
}

uint32_t uniFwdlPcieDlBlock(struct ADAPTER *prAdapter, uint8_t *prBuff,
			    uint32_t u4BuffSize)
{
	struct UNI_FWDL_CTX *prCtx = prAdapter->prUniFwdlCtx;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx =
		(struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	struct SLOT_TABLE *prSlotTable = &prUniFwdlPcieCtx->rSlotTable;
	struct SLOT_ENTRY *prEntry;
	uint32_t u4DlSize = 0, u4DlSlotSize, u4SlotNum = 0,
		u4Status = WLAN_STATUS_SUCCESS;
	uint8_t *prPos = prBuff;

	if (!(prUniFwdlPcieCtx->u4SyncInfo &
	      BIT(UNI_FWDL_SYNC_INFO_SUPPORT_SLOT_DL))) {
		DBGLOG(UNI_FWDL, ERROR,
			"Unexpect behavior for Non-SLOT-DL mode\n");
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	if (uniFwdlPcieWaitCommState(prAdapter, prUniFwdlPcieCtx,
				     UNI_FWDL_COMM_STATE_SLOT_DL,
				     SLOT_TIMEOUT_MS) == FALSE) {
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	DBGLOG(UNI_FWDL, INFO, "u4BuffSize=0x%x\n",
		u4BuffSize);

	prUniFwdlPcieCtx->fgSlotDownloading = TRUE;

	do {
		if (uniFwdlPcieWaitSlotNonFull(prAdapter, prUniFwdlPcieCtx,
					       SLOT_TIMEOUT_MS) == FALSE) {
			u4Status = WLAN_STATUS_FAILURE;
			break;
		}

		prEntry = prSlotTable->prSlotEntries[
			prSlotTable->u4SlotRdyIdx];
		u4DlSlotSize = kal_min_t(uint32_t,
					 prEntry->rDmaMem.alloc_size,
					 (u4BuffSize - u4DlSize));

		kalMemCopyToIo(prEntry->rDmaMem.va, prPos, u4DlSlotSize);
		INC_SLOT_RDY_IDX(prSlotTable->u4SlotRdyIdx,
				 prSlotTable->u4SlotNum);
		uniFwdlShmWrSlotRdyIdx(&prUniFwdlPcieCtx->rShmCtx,
				       prSlotTable->u4SlotRdyIdx);

		uniFwdlShmWrMsgId(&prUniFwdlPcieCtx->rShmCtx,
				  UNI_FWDL_MSG_ID_SLOT_IDX_UPDATE);
		INC_MSG_TRIGGER_IDX(prUniFwdlPcieCtx->u2MsgTriggerIdx);
		uniFwdlShmWrMsgIdx(&prUniFwdlPcieCtx->rShmCtx,
				   prUniFwdlPcieCtx->u2MsgTriggerIdx);
		u4SlotNum++;

		DBGLOG(UNI_FWDL, LOUD,
			"msg_idx=%u slot_rdy_idx=%u pa=0x%llx size=0x%x\n",
			prUniFwdlPcieCtx->u2MsgTriggerIdx,
			prSlotTable->u4SlotRdyIdx,
			(uint64_t)prEntry->rDmaMem.pa,
			u4DlSlotSize);

		uniFwdlPcieTriggerWfFwdlDoorbell(prAdapter, prUniFwdlPcieCtx,
						 DOORBELL_TYPE_SLOT);

		prPos += u4DlSlotSize;
		u4DlSize += u4DlSlotSize;
	} while (u4DlSize < u4BuffSize);

	if (uniFwdlPcieWaitSlotEmpty(prAdapter, prUniFwdlPcieCtx,
				     SLOT_TIMEOUT_MS) == FALSE) {
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	prUniFwdlPcieCtx->fgSlotDownloading = FALSE;

exit:
	DBGLOG(UNI_FWDL, INFO, "u4SlotNum=%u u4Status=0x%x\n",
		u4SlotNum, u4Status);
	if (u4Status != WLAN_STATUS_SUCCESS)
		uniFwdlPcieDump(prAdapter);
	return u4Status;
}

static
uint32_t uniFwdlPcieSendStartDlMsg(struct ADAPTER *prAdapter,
				   struct UNI_FWLD_PCIE_CTX *prHifCtx,
				   enum UNI_FWDL_HIF_DL_RADIO_TYPE eRadio,
				   struct START_DL_PARAMS *prParams)
{
	struct SLOT_TABLE *prSlotTable;
	struct HIF_MEM *prSlotTblDma;
	uint32_t u4SyncInfo, u4Status = WLAN_STATUS_SUCCESS;

	prSlotTable = &prHifCtx->rSlotTable;
	prSlotTblDma = &prSlotTable->rDmaMem;
	u4SyncInfo = prHifCtx->u4SyncInfo;

	uniFwdlShmWrRadioType(&prHifCtx->rShmCtx, prParams->eRadio);

	if (u4SyncInfo & BIT(UNI_FWDL_SYNC_INFO_SUPPORT_SLOT_DL)) {
		uniFwdlShmWrSecSlotTblAddr(&prHifCtx->rShmCtx,
					   prSlotTblDma->pa);
		uniFwdlShmWrSecSlotTblSize(&prHifCtx->rShmCtx,
					   prSlotTblDma->alloc_size);
		uniFwdlShmWrSlotNum(&prHifCtx->rShmCtx,
				    prSlotTable->u4SlotNum);
		uniFwdlShmWrSlotSize(&prHifCtx->rShmCtx,
				     DEFAULT_SLOT_SIZE);
		uniFwdlShmWrDlSize(&prHifCtx->rShmCtx,
				   prParams->u4HeaderSz);

		if (prParams->u4CoDlWfFwSize > 0)
			uniFwdlShmWrCoDlSize_WF(&prHifCtx->rShmCtx,
						prParams->u4CoDlWfHeaderSz);

		if (prParams->u4CoDlBtFwSize > 0)
			uniFwdlShmWrCoDlSize_BT(&prHifCtx->rShmCtx,
						prParams->u4CoDlBtHeaderSz);

		if (prParams->u4CoDlZbFwSize > 0)
			uniFwdlShmWrCoDlSize_ZB(&prHifCtx->rShmCtx,
						prParams->u4CoDlZbHeaderSz);

		DBGLOG(UNI_FWDL, INFO,
			"slot_tbl=0x%llx slot_tbl_sz=0x%x slot_num=%u slot_sz=0x%x header_sz=0x%x co_dl[wf=0x%x bt=0x%x zb=0x%x]\n",
			(uint64_t)prSlotTblDma->pa,
			prSlotTblDma->alloc_size,
			prSlotTable->u4SlotNum,
			DEFAULT_SLOT_SIZE,
			prParams->u4HeaderSz,
			prParams->u4CoDlWfHeaderSz,
			prParams->u4CoDlBtHeaderSz,
			prParams->u4CoDlZbHeaderSz);
	} else {
		struct SLOT_ENTRY *prSlotEntry;
		phys_addr_t pa_offset;
		void *va_offset;
		uint32_t size_offset = 0;

		if (!prParams->prFwBuffer || prParams->u4FwSize == 0) {
			DBGLOG(UNI_FWDL, ERROR,
				"Invalid fw binary 0x%p %u\n",
				prParams->prFwBuffer,
				prParams->u4FwSize);
			u4Status = WLAN_STATUS_FAILURE;
			goto exit;
		}

		prSlotEntry = prSlotTable->prSlotEntries[0];

		va_offset = prSlotEntry->rDmaMem.va;
		pa_offset = prSlotEntry->rDmaMem.pa;
		kalMemCopyToIo(va_offset,
			       prParams->prFwBuffer,
			       prParams->u4FwSize);
		uniFwdlShmWrDlAddr(&prHifCtx->rShmCtx, pa_offset);
		uniFwdlShmWrDlSize(&prHifCtx->rShmCtx, prParams->u4FwSize);
		DBGLOG(UNI_FWDL, INFO,
			"Image pa=0x%llx size=0x%x co_dl[wf=0x%x bt=0x%x zb=0x%x]\n",
			(uint64_t)pa_offset,
			prParams->u4FwSize,
			prParams->u4CoDlWfFwSize,
			prParams->u4CoDlBtFwSize,
			prParams->u4CoDlZbFwSize);
		size_offset += prParams->u4FwSize;
		va_offset += size_offset;
		pa_offset += size_offset;

		if (prParams->u4CoDlWfFwSize > 0) {
			kalMemCopyToIo(va_offset,
				       prParams->prCoDlWfFwBuffer,
				       prParams->u4CoDlWfFwSize);
			uniFwdlShmWrCoDlAddr_WF(&prHifCtx->rShmCtx,
						pa_offset);
			uniFwdlShmWrCoDlSize_WF(&prHifCtx->rShmCtx,
						prParams->u4CoDlWfFwSize);
			size_offset += prParams->u4CoDlWfFwSize;
			va_offset += size_offset;
			pa_offset += size_offset;
		}

		if (prParams->u4CoDlBtFwSize > 0) {
			kalMemCopyToIo(va_offset,
				       prParams->prCoDlBtFwBuffer,
				       prParams->u4CoDlBtFwSize);
			uniFwdlShmWrCoDlAddr_BT(&prHifCtx->rShmCtx,
						pa_offset);
			uniFwdlShmWrCoDlSize_BT(&prHifCtx->rShmCtx,
						prParams->u4CoDlBtFwSize);
			size_offset += prParams->u4CoDlBtFwSize;
			va_offset += size_offset;
			pa_offset += size_offset;
		}

		if (prParams->u4CoDlZbFwSize > 0) {
			kalMemCopyToIo(va_offset,
				       prParams->prCoDlZbFwBuffer,
				       prParams->u4CoDlZbFwSize);
			uniFwdlShmWrCoDlAddr_ZB(&prHifCtx->rShmCtx,
						pa_offset);
			uniFwdlShmWrCoDlSize_ZB(&prHifCtx->rShmCtx,
						prParams->u4CoDlZbFwSize);
			size_offset += prParams->u4CoDlZbFwSize;
			va_offset += size_offset;
			pa_offset += size_offset;
		}
	}

	uniFwdlShmWrSyncInfo(&prHifCtx->rShmCtx, u4SyncInfo);

	uniFwdlShmWrCalibrationAction(&prHifCtx->rShmCtx,
				      prParams->eAction);

	if (u4SyncInfo & BIT(UNI_FWDL_SYNC_INFO_CO_DL))
		uniFwdlShmWrCoDlRadio(&prHifCtx->rShmCtx,
				      prParams->ucCoDlRadioBitmap);

	if (u4SyncInfo & BIT(UNI_FWDL_SYNC_INFO_FW_TIMEOUT))
		uniFwdlShmWrTODuration(&prHifCtx->rShmCtx,
				       prParams->u4FwTimeoutDuration);

exit:
	return u4Status;
}

uint32_t uniFwdlPcieSendMsg(struct ADAPTER *prAdapter,
			    enum UNI_FWDL_HIF_DL_RADIO_TYPE eRadio,
			    uint8_t ucMsgId,
			    uint8_t *prMsgData, uint32_t u4MsgDataSz)
{
	struct UNI_FWDL_CTX *prCtx = prAdapter->prUniFwdlCtx;
	struct UNI_FWLD_PCIE_CTX *prHifCtx =
		(struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	uint32_t u4Status = WLAN_STATUS_SUCCESS;

	KAL_SPIN_LOCK_DECLARATION();

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	DBGLOG(UNI_FWDL, INFO, "radio=%u msg=%u\n",
		eRadio, ucMsgId);

	switch (ucMsgId) {
	case UNI_FWDL_MSG_ID_START_DL:
	{
		struct START_DL_PARAMS *prParams;

		prParams = (struct START_DL_PARAMS *)prMsgData;

		u4Status = uniFwdlPcieSendStartDlMsg(prAdapter, prHifCtx,
						     eRadio, prParams);
		if (u4Status != WLAN_STATUS_SUCCESS)
			goto exit;
	}
		break;
	case UNI_FWDL_MSG_ID_RESUME_DL:
		/* do nothing */
		break;
	case UNI_FWDL_MSG_ID_SET_SKU_CONFIG:
		/* do nothing */
		break;
	case UNI_FWDL_MSG_ID_HOST_EMI_ADDR_UPDATE:
	{
		struct UNI_FWDL_MSG_HOST_EMI_ADDR_UPDATE *prMsg =
			(struct UNI_FWDL_MSG_HOST_EMI_ADDR_UPDATE *)prMsgData;

		DBGLOG(UNI_FWDL, INFO,
			"RW addr=0x%llx size=%lu, RO addr=0x%llx size=%lu\n",
			prMsg->u8RwShmAddr, prMsg->u4RwShmSize,
			prMsg->u8RoShmAddr, prMsg->u4RoShmSize);

		uniFwdlShmWrCtxInfoAddr_A(&prHifCtx->rShmCtx,
					  prMsg->u8RwShmAddr);
		uniFwdlShmWrCtxInfoSize_A(&prHifCtx->rShmCtx,
					  prMsg->u4RwShmSize);
		uniFwdlShmWrCtxInfoAddr_B(&prHifCtx->rShmCtx,
					  prMsg->u8RoShmAddr);
		uniFwdlShmWrCtxInfoSize_B(&prHifCtx->rShmCtx,
					  prMsg->u4RoShmSize);
	}
		break;
	default:
		u4Status = WLAN_STATUS_NOT_ACCEPTED;
		goto exit;
	}

	uniFwdlShmWrRadioType(&prHifCtx->rShmCtx, eRadio);

	uniFwdlShmWrMsgId(&prHifCtx->rShmCtx, ucMsgId);
	INC_MSG_TRIGGER_IDX(prHifCtx->u2MsgTriggerIdx);
	uniFwdlShmWrMsgIdx(&prHifCtx->rShmCtx,
			   prHifCtx->u2MsgTriggerIdx);

	uniFwdlPcieTriggerWfFwdlDoorbell(prAdapter, prHifCtx,
					 DOORBELL_TYPE_MSG);

	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	if (uniFwdlPcieWaitMsgDone(prAdapter, prHifCtx,
				   MSG_TIMEOUT_MS) == FALSE) {
		u4Status = WLAN_STATUS_FAILURE;
		goto exit;
	}

	switch (ucMsgId) {
	case UNI_FWDL_MSG_ID_SET_SKU_CONFIG:
		if (uniFwdlPcieWaitNotif(prAdapter, prHifCtx,
					 UNI_FWDL_NOTIF_ID_SKU_CONFIG_RESP,
					 MSG_TIMEOUT_MS) == FALSE) {
			u4Status = WLAN_STATUS_FAILURE;
			goto exit;
		}
		break;
	case UNI_FWDL_MSG_ID_HOST_EMI_ADDR_UPDATE:
		if (uniFwdlPcieWaitNotif(prAdapter, prHifCtx,
					 UNI_FWDL_NOTIF_ID_EMI_ADDR_UPDATE,
					 MSG_TIMEOUT_MS) == FALSE) {
			u4Status = WLAN_STATUS_FAILURE;
			goto exit;
		}
		break;
	default:
		break;
	}

exit:
	DBGLOG(UNI_FWDL, INFO, "status=0x%x\n", u4Status);
	return u4Status;
}

static void uniFwdlPcieHandleMsgUpdate(struct ADAPTER *prAdapter,
				       struct UNI_FWLD_PCIE_CTX *prCtx)
{
	uint16_t u2MsgDoneIdx = prCtx->u2MsgDoneIdx;

	uniFwdlShmRdMsgDoneIdx(&prCtx->rShmCtx, &u2MsgDoneIdx);
	if (prCtx->u2MsgDoneIdx == u2MsgDoneIdx)
		return;

	DBGLOG(UNI_FWDL, INFO,
		"Msg done idx update %u -> %u\n",
		prCtx->u2MsgDoneIdx,
		u2MsgDoneIdx);
	prCtx->u2MsgDoneIdx = u2MsgDoneIdx;
}

static void uniFwdlPcieHandleNotifUpdate(struct ADAPTER *prAdapter,
					 struct UNI_FWLD_PCIE_CTX *prCtx)
{
	uint16_t u2NotifTriggerIdx = prCtx->u2NotifDoneIdx;
	uint16_t u2NotifId = UNI_FWDL_NOTIF_ID_NUM;

	uniFwdlShmRdNotifIdx(&prCtx->rShmCtx, &u2NotifTriggerIdx);
	if (prCtx->u2NotifDoneIdx == u2NotifTriggerIdx)
		goto exit;

	uniFwdlShmRdNotifId(&prCtx->rShmCtx, &u2NotifId);

	DBGLOG(UNI_FWDL, INFO,
		"notif id=%u idx=%u\n",
		u2NotifId, u2NotifTriggerIdx);

	switch (u2NotifId) {
	case UNI_FWDL_NOTIF_ID_NROM_PATCH_DONE:
	{
		struct UNI_FWDL_NOTIF_NROM_PATCH_DONE rDone;
		uint16_t u2RadioType = UNI_FWDL_HIF_DL_RADIO_TYPE_RESERVED;

		uniFwdlShmRdBlockRadio(&prCtx->rShmCtx,
				       &u2RadioType);

		kalMemZero(&rDone, sizeof(rDone));
		rDone.eRadioType =
			(enum UNI_FWDL_HIF_DL_RADIO_TYPE)u2RadioType;

		if (prCtx->pfnNotifCb)
			prCtx->pfnNotifCb(prAdapter, u2NotifId,
					  (uint8_t *)&rDone,
					  sizeof(rDone));
	}
		break;

	case UNI_FWDL_NOTIF_ID_DL_DONE:
	{
		struct UNI_FWDL_NOTIF_DL_DONE rDlDone;
		uint16_t u2RadioType = UNI_FWDL_HIF_DL_RADIO_TYPE_RESERVED;

		uniFwdlShmRdBlockRadio(&prCtx->rShmCtx, &u2RadioType);

		kalMemZero(&rDlDone, sizeof(rDlDone));
		rDlDone.eRadioType =
			(enum UNI_FWDL_HIF_DL_RADIO_TYPE)u2RadioType;

		if (prCtx->pfnNotifCb)
			prCtx->pfnNotifCb(prAdapter, u2NotifId,
					  (uint8_t *)&rDlDone,
					  sizeof(rDlDone));
	}
		break;

	case UNI_FWDL_NOTIF_ID_FWDL_RESP:
	{
		struct UNI_FWDL_NOTIF_FWDL_RESP rResp;
		uint32_t u4CommState = UNI_FWDL_COMM_STATE_MSG_NOTIF;
		uint32_t u4Resp = UNI_FWDL_RESP_STATUS_DEFAULT;
		uint16_t u2BlkRadio = UNI_FWDL_HIF_DL_RADIO_TYPE_RESERVED;
		uint16_t u2BlkId = UNI_FWDL_MAX_SECTION_NUM + 1;
		uint16_t u2ErrorCode = 0;

		uniFwdlShmRdBlockRadio(&prCtx->rShmCtx, &u2BlkRadio);
		uniFwdlShmRdDlResp(&prCtx->rShmCtx, &u4Resp);
		uniFwdlShmRdBlockId(&prCtx->rShmCtx, &u2BlkId);
		uniFwdlShmRdErrorCode(&prCtx->rShmCtx, &u2ErrorCode);
		uniFwdlShmRdCommState(&prCtx->rShmCtx, &u4CommState);

		kalMemZero(&rResp, sizeof(rResp));
		rResp.eDlRadio = (enum UNI_FWDL_HIF_DL_RADIO_TYPE)u2BlkRadio;
		rResp.eResp = (enum UNI_FWDL_RESP_STATUS)u4Resp;
		rResp.u2DlBlockId = u2BlkId;
		rResp.u2ErrorCode = u2ErrorCode;
		rResp.eCommState = (enum UNI_FWDL_COMM_STATE)u4CommState;

		if (prCtx->pfnNotifCb)
			prCtx->pfnNotifCb(prAdapter, u2NotifId,
					  (uint8_t *)&rResp,
					  sizeof(rResp));
	}
		break;

	case UNI_FWDL_NOTIF_ID_BOOT_STAGE:
	{
		struct UNI_FWDL_NOTIF_BOOT_STAGE rStage;
		uint32_t u4BootStage;

		uniFwdlShmRdBootStage(&prCtx->rShmCtx, &u4BootStage);

		kalMemZero(&rStage, sizeof(rStage));
		rStage.eBootStage = (enum BOOT_STAGE)u4BootStage;

		if (prCtx->pfnNotifCb)
			prCtx->pfnNotifCb(prAdapter, u2NotifId,
					  (uint8_t *)&rStage,
					  sizeof(rStage));
	}
		break;

	case UNI_FWDL_NOTIF_ID_SKU_CONFIG_RESP:
		break;

	case UNI_FWDL_NOTIF_ID_EMI_ADDR_UPDATE:
		break;

	default:
		DBGLOG(UNI_FWDL, WARN,
			"Unknown notif id %u\n",
			u2NotifId);
		break;
	}

exit:
	if (prCtx->u2NotifDoneIdx != u2NotifTriggerIdx) {
		DBGLOG(UNI_FWDL, INFO,
			"Notif done idx update %u -> %u\n",
			prCtx->u2NotifDoneIdx,
			u2NotifTriggerIdx);

		prCtx->u2NotifDoneIdx = u2NotifTriggerIdx;

		uniFwdlShmWrNotifDoneIdx(&prCtx->rShmCtx,
					 prCtx->u2NotifDoneIdx);

		if (u2NotifId == UNI_FWDL_NOTIF_ID_EMI_ADDR_UPDATE)
			uniFwdlShmChangeEmiMode(prAdapter, &prCtx->rShmCtx);

		uniFwdlPcieTriggerWfFwdlDoorbell(prAdapter, prCtx,
						 DOORBELL_TYPE_NOTIF);

		prCtx->u2LastNotifId = u2NotifId;
	}
}

static void uniFwdlPcieHandleSlotUpdate(struct ADAPTER *prAdapter,
					struct UNI_FWLD_PCIE_CTX *prCtx)
{
	struct SLOT_TABLE *prSlotTable = &prCtx->rSlotTable;
	uint32_t u4SlotDoneIdx = prSlotTable->u4SlotDoneIdx;
	uint16_t u2NotifTriggerIdx = prCtx->u2NotifDoneIdx;

	if ((prCtx->u4SyncInfo & BIT(UNI_FWDL_SYNC_INFO_SUPPORT_SLOT_DL)) == 0)
		return;
	else if (prCtx->fgSlotDownloading == FALSE)
		return;

	uniFwdlShmRdSlotDoneIdx(&prCtx->rShmCtx, &u4SlotDoneIdx);
	if (prSlotTable->u4SlotDoneIdx == u4SlotDoneIdx)
		return;

	DBGLOG(UNI_FWDL, LOUD,
		"Slot done idx update %u -> %u\n",
		prSlotTable->u4SlotDoneIdx,
		u4SlotDoneIdx);
	prSlotTable->u4SlotDoneIdx = u4SlotDoneIdx;

	uniFwdlShmRdNotifIdx(&prCtx->rShmCtx, &u2NotifTriggerIdx);
	if (prCtx->u2NotifDoneIdx != u2NotifTriggerIdx) {
		DBGLOG(UNI_FWDL, LOUD,
			"Notif done idx update %u -> %u\n",
			prCtx->u2NotifDoneIdx,
			u2NotifTriggerIdx);

		prCtx->u2NotifDoneIdx = u2NotifTriggerIdx;

		uniFwdlShmWrNotifDoneIdx(&prCtx->rShmCtx,
					 prCtx->u2NotifDoneIdx);
	}
}

irqreturn_t uniFwdlPcieIrqTopHandler(int irq, void *dev_instance)
{
	disable_irq_nosync(irq);
	return IRQ_WAKE_THREAD;
}

irqreturn_t uniFwdlPcieIrqMsgHandler(int irq, void *dev_instance)
{
	struct GLUE_INFO *prGlueInfo = (struct GLUE_INFO *)dev_instance;
	struct ADAPTER *prAdapter;
	struct UNI_FWDL_CTX *prCtx;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx;

	KAL_SPIN_LOCK_DECLARATION();

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter) {
		DBGLOG(HAL, WARN, "NULL prAdapter.\n");
		goto exit;
	}

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	prCtx = prAdapter->prUniFwdlCtx;
	prUniFwdlPcieCtx = (struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	if (!prUniFwdlPcieCtx) {
		DBGLOG(UNI_FWDL, WARN,
			"Skip irq due to NOT in downloading state\n");
		goto release_lock;
	}

	uniFwdlPcieHandleMsgUpdate(prAdapter, prUniFwdlPcieCtx);
	uniFwdlPcieHandleSlotUpdate(prAdapter,
				    prUniFwdlPcieCtx);
	uniFwdlPcieHandleNotifUpdate(prAdapter,
				     prUniFwdlPcieCtx);

release_lock:
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);
exit:
	enable_irq(irq);
	return IRQ_HANDLED;
}

irqreturn_t uniFwdlPcieIrqNotifHandler(int irq, void *dev_instance)
{
	struct GLUE_INFO *prGlueInfo = (struct GLUE_INFO *)dev_instance;
	struct ADAPTER *prAdapter;
	struct UNI_FWDL_CTX *prCtx;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx;

	KAL_SPIN_LOCK_DECLARATION();

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter) {
		DBGLOG(HAL, WARN, "NULL prAdapter.\n");
		goto exit;
	}

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	prCtx = prAdapter->prUniFwdlCtx;
	prUniFwdlPcieCtx = (struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	if (!prUniFwdlPcieCtx) {
		DBGLOG(UNI_FWDL, WARN,
			"Skip irq due to NOT in downloading state\n");
		goto release_lock;
	}

	uniFwdlPcieHandleNotifUpdate(prAdapter, prUniFwdlPcieCtx);

release_lock:
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);
exit:
	enable_irq(irq);
	return IRQ_HANDLED;
}

irqreturn_t uniFwdlPcieIrqSlotHandler(int irq, void *dev_instance)
{
	struct GLUE_INFO *prGlueInfo = (struct GLUE_INFO *)dev_instance;
	struct ADAPTER *prAdapter;
	struct UNI_FWDL_CTX *prCtx;
	struct UNI_FWLD_PCIE_CTX *prUniFwdlPcieCtx;

	KAL_SPIN_LOCK_DECLARATION();

	prAdapter = prGlueInfo->prAdapter;
	if (!prAdapter) {
		DBGLOG(HAL, WARN, "NULL prAdapter.\n");
		goto exit;
	}

	KAL_ACQUIRE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);

	prCtx = prAdapter->prUniFwdlCtx;
	prUniFwdlPcieCtx = (struct UNI_FWLD_PCIE_CTX *)prCtx->prHifCtx;
	if (!prUniFwdlPcieCtx) {
		DBGLOG(UNI_FWDL, WARN,
			"Skip irq due to NOT in downloading state\n");
		goto release_lock;
	}

	uniFwdlPcieHandleSlotUpdate(prAdapter, prUniFwdlPcieCtx);

release_lock:
	KAL_RELEASE_SPIN_LOCK(prAdapter, SPIN_LOCK_UNI_FWDL);
exit:
	enable_irq(irq);
	return IRQ_HANDLED;
}
