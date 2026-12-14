// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include "precomp.h"
#include "uni_fw_dl_shm_mt6657.h"


#if (CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM == 1)
#define SHM_RD_FIELD_EMI(__ctx, __offset, __mask, _shift, __val)	\
do {									\
	uint32_t __v = *(uint32_t *)((__ctx)->rRoMem.va + (__offset));	\
	__v &= (__mask);						\
	__v >>= (_shift);						\
	*__val = __v;							\
} while (0)
#define SHM_WR_FIELD_EMI(__ctx, __offset, __mask, _shift, __val)	\
do {									\
	uint32_t *__v = (uint32_t *)((__ctx)->rRwMem.va + (__offset));	\
	*__v &= ~(__mask);						\
	*__v |= (((__val) << (_shift)) & (__mask));			\
} while (0)
#else
#define SHM_RD_FIELD_EMI
#define SHM_WR_FIELD_EMI
#endif /* CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM */

#define SHM_RD_FIELD_MMIO(__ctx, __offset, __mask, _shift, __val)	\
do {									\
	uint32_t __v = 0;						\
	HAL_RMCR_RD(ONOFF_READ, (__ctx)->ad,				\
		    ((__offset) + SHM_RO_BASE_ADDR), &__v);		\
	__v &= (__mask);						\
	__v = (__v >> (_shift));					\
	kalMemCopy(__val, &__v, sizeof(__v));				\
} while (0)
#define SHM_WR_FIELD_MMIO(__ctx, __offset, __mask, _shift, __val)	\
do {									\
	uint32_t __v = 0;						\
	HAL_RMCR_RD(ONOFF_READ, (__ctx)->ad,				\
		    ((__offset) + SHM_RW_BASE_ADDR), &__v);		\
	__v &= ~(__mask);						\
	__v |= (((__val) << (_shift)) & (__mask));			\
	HAL_MCR_WR((__ctx)->ad, ((__offset) + SHM_RW_BASE_ADDR), __v);	\
} while (0)

#define SHM_RD_FIELD(__ctx, __offset, __mask, _shift, __val)		\
do {									\
	if ((__ctx)->fgEmiMode) {					\
		SHM_RD_FIELD_EMI(__ctx, __offset, __mask, _shift,	\
				 __val);				\
	} else {							\
		SHM_RD_FIELD_MMIO(__ctx, __offset, __mask, _shift,	\
				  __val);				\
	}								\
} while (0)
#define SHM_WR_FIELD(__ctx, __offset, __mask, _shift, __val)		\
do {									\
	if ((__ctx)->fgEmiMode) {					\
		SHM_WR_FIELD_EMI(__ctx, __offset, __mask, _shift,	\
				 __val);				\
	} else {							\
		SHM_WR_FIELD_MMIO(__ctx, __offset, __mask, _shift,	\
				  __val);				\
	}								\
} while (0)

uint32_t mt6657_shm_init(struct ADAPTER *ad, struct UNI_FWLD_SHM_CTX *ctx,
			 struct HIF_MEM *rw_rsv_mem, uint32_t rw_rsv_mem_sz,
			 uint32_t *rw_rsv_mem_used_sz,
			 struct HIF_MEM *ro_rsv_mem, uint32_t ro_rsv_mem_sz,
			 uint32_t *ro_rsv_mem_used_sz)
{
#if (CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM == 1)
	uint32_t status;

	if (!ro_rsv_mem || ro_rsv_mem_sz == 0 ||
	    !rw_rsv_mem || rw_rsv_mem_sz == 0) {
		DBGLOG(UNI_FWDL, ERROR,
			"Invalid rw_rsv_mem=0x%p rw_rsv_mem_sz=0x%x ro_rsv_mem=0x%p ro_rsv_mem_sz=0x%x\n",
			ro_rsv_mem, ro_rsv_mem_sz,
			rw_rsv_mem, rw_rsv_mem_sz);
		status = WLAN_STATUS_INVALID_DATA;
		goto exit;
	}

	if (rw_rsv_mem_sz >= SHM_RW_SIZE) {
		ctx->rRwMem.va = rw_rsv_mem->va;
		ctx->rRwMem.pa = rw_rsv_mem->pa;
		ctx->rRwMem.alloc_size = SHM_RW_SIZE;

		*rw_rsv_mem_used_sz = SHM_RW_SIZE;
	} else {
		DBGLOG(UNI_FWDL, ERROR,
			"No available mem for RW, %u < %u\n",
			rw_rsv_mem_sz,
			SHM_RW_SIZE);
		status = WLAN_STATUS_RESOURCES;
		goto exit;
	}

	if (ro_rsv_mem_sz >= SHM_RO_SIZE) {
		ctx->rRoMem.va = ro_rsv_mem->va;
		ctx->rRoMem.pa = ro_rsv_mem->pa;
		ctx->rRoMem.alloc_size = SHM_RO_SIZE;

		*rw_rsv_mem_used_sz = SHM_RO_SIZE;
	} else {
		DBGLOG(UNI_FWDL, ERROR,
			"No available mem for RO, %u < %u\n",
			ro_rsv_mem_sz,
			SHM_RO_SIZE);
		status = WLAN_STATUS_RESOURCES;
		goto exit;
	}

	status = WLAN_STATUS_SUCCESS;

exit:
	return status;
#else
	return WLAN_STATUS_SUCCESS;
#endif /* CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM */
}

void mt6657_shm_deinit(struct ADAPTER *ad, struct UNI_FWLD_SHM_CTX *ctx)
{
}

void mt6657_shm_dump(struct ADAPTER *ad, struct UNI_FWLD_SHM_CTX *ctx)
{
	uint32_t u4Idx;
	uint8_t *prDbgBuffer = NULL;
	u_int8_t fgRet;

	DBGLOG(UNI_FWDL, INFO, "fgEmiMode=%d\n", ctx->fgEmiMode);

	prDbgBuffer = kalMemZAlloc(SHM_RW_SIZE, PHY_MEM_TYPE);
	if (prDbgBuffer) {
		HAL_RMCR_RD_RANGE(ONOFF_DBG,
				  ad,
				  SHM_RW_BASE_ADDR,
				  prDbgBuffer,
				  SHM_RW_SIZE,
				  fgRet);

		DBGLOG(UNI_FWDL, INFO, "Dump RW mem, size=%d\n", SHM_RW_SIZE);
		for (u4Idx = 0; u4Idx < SHM_RW_SIZE; u4Idx += 4) {
#if (CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM == 1)
			DBGLOG(UNI_FWDL, INFO, "\t[0x%08x]=[0x%08x][0x%08x]\n",
				SHM_RW_BASE_ADDR + u4Idx,
				*(uint32_t *)(prDbgBuffer + u4Idx),
				*(uint32_t *)(ctx->rRwMem.va + u4Idx));
#else
			DBGLOG(UNI_FWDL, INFO, "\t[0x%08x]=[0x%08x]\n",
				SHM_RW_BASE_ADDR + u4Idx,
				*(uint32_t *)(prDbgBuffer + u4Idx));
#endif /* CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM */
		}

		prDbgBuffer = NULL;
		kalMemFree(prDbgBuffer, PHY_MEM_TYPE, SHM_RW_SIZE);
	}

	prDbgBuffer = kalMemZAlloc(SHM_RO_SIZE, PHY_MEM_TYPE);
	if (prDbgBuffer) {
		HAL_RMCR_RD_RANGE(ONOFF_DBG,
				  ad,
				  SHM_RO_BASE_ADDR,
				  prDbgBuffer,
				  SHM_RO_SIZE,
				  fgRet);

		DBGLOG(UNI_FWDL, INFO, "Dump RO mem, size=%d\n", SHM_RO_SIZE);
		for (u4Idx = 0; u4Idx < SHM_RO_SIZE; u4Idx += 4) {
#if (CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM == 1)
			DBGLOG(UNI_FWDL, INFO, "\t[0x%08x]=[0x%08x][0x%08x]\n",
				SHM_RO_BASE_ADDR + u4Idx,
				*(uint32_t *)(prDbgBuffer + u4Idx),
				*(uint32_t *)(ctx->rRoMem.va + u4Idx));
#else
			DBGLOG(UNI_FWDL, INFO, "\t[0x%08x]=[0x%08x]\n",
				SHM_RO_BASE_ADDR + u4Idx,
				*(uint32_t *)(prDbgBuffer + u4Idx));
#endif /* CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM */
		}

		prDbgBuffer = NULL;
		kalMemFree(prDbgBuffer, PHY_MEM_TYPE, SHM_RO_SIZE);
	}
}

#if (CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM == 1)
uint32_t mt6657_shm_change_to_emi_mode(struct ADAPTER *ad,
				   struct UNI_FWLD_SHM_CTX *ctx)
{
	uint8_t *prBuffer;
	u_int8_t fgRet;

	prBuffer = kalMemZAlloc(SHM_RW_SIZE, PHY_MEM_TYPE);
	if (!prBuffer) {
		DBGLOG(UNI_FWDL, ERROR, "Alloc mem failed.\n");
		return WLAN_STATUS_FAILURE;
	}

	HAL_RMCR_RD_RANGE(ONOFF_READ, ad, SHM_RW_BASE_ADDR,
			  prBuffer, SHM_RW_SIZE,
			  fgRet);

	kalMemCopyToIo(ctx->rRwMem.va, prBuffer, SHM_RW_SIZE);

	kalMemFree(prBuffer, PHY_MEM_TYPE, SHM_RW_SIZE);

	return WLAN_STATUS_SUCCESS;
}
#endif /* CFG_SUPPORT_UNI_FWDL_EMI_SHARED_MEM */

void mt6657_write_sync_info(struct UNI_FWLD_SHM_CTX *ctx, uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_SYNC_INFO_ADDR,
		     SHM_SYNC_INFO_MASK,
		     SHM_SYNC_INFO_SHFT,
		     value);
}

void mt6657_write_timeout_duration(struct UNI_FWLD_SHM_CTX *ctx,
				   uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_TIMEOUT_DURATION_ADDR,
		     SHM_TIMEOUT_DURATION_MASK,
		     SHM_TIMEOUT_DURATION_SHFT,
		     value);
}

void mt6657_write_msg_idx(struct UNI_FWLD_SHM_CTX *ctx, uint16_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_MSG_IDX_ADDR,
		     SHM_MSG_IDX_MASK,
		     SHM_MSG_IDX_SHFT,
		     value);
}

void mt6657_write_msg_id(struct UNI_FWLD_SHM_CTX *ctx, uint16_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_MSG_ID_ADDR,
		     SHM_MSG_ID_MASK,
		     SHM_MSG_ID_SHFT,
		     value);
}

void mt6657_write_calibration_action(struct UNI_FWLD_SHM_CTX *ctx,
				     uint8_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CALIBRATION_ACTION_ADDR,
		     SHM_CALIBRATION_ACTION_MASK,
		     SHM_CALIBRATION_ACTION_SHFT,
		     value);
}

void mt6657_write_radio_type(struct UNI_FWLD_SHM_CTX *ctx, uint16_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_MSG_RADIO_TYPE_ADDR,
		     SHM_MSG_RADIO_TYPE_MASK,
		     SHM_MSG_RADIO_TYPE_SHFT,
		     value);
}

void mt6657_write_dl_addr(struct UNI_FWLD_SHM_CTX *ctx, uint64_t value)
{
	uint32_t addr;

	addr = (value >> DMA_BITS_OFFSET) & DMA_HIGHER_BITS_MASK;
	SHM_WR_FIELD(ctx,
		     SHM_DL_ADDR_ADDR + 0x4,
		     SHM_DL_ADDR_MASK,
		     SHM_DL_ADDR_SHFT,
		     addr);

	addr = (value & DMA_LOWER_32BITS_MASK);
	SHM_WR_FIELD(ctx,
		     SHM_DL_ADDR_ADDR,
		     SHM_DL_ADDR_MASK,
		     SHM_DL_ADDR_SHFT,
		     addr);
}

void mt6657_write_dl_size(struct UNI_FWLD_SHM_CTX *ctx, uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_DL_SIZE_ADDR,
		     SHM_DL_SIZE_MASK,
		     SHM_DL_SIZE_SHFT,
		     value);
}

void mt6657_write_slot_tbl_addr(struct UNI_FWLD_SHM_CTX *ctx, uint64_t value)
{
	uint32_t addr;

	addr = (value >> DMA_BITS_OFFSET) & DMA_HIGHER_BITS_MASK;
	SHM_WR_FIELD(ctx,
		     SHM_SLOT_TABLE_ADDR_ADDR + 0x4,
		     SHM_SLOT_TABLE_ADDR_MASK,
		     SHM_SLOT_TABLE_ADDR_SHFT,
		     addr);

	addr = (value & DMA_LOWER_32BITS_MASK);
	SHM_WR_FIELD(ctx,
		     SHM_SLOT_TABLE_ADDR_ADDR,
		     SHM_SLOT_TABLE_ADDR_MASK,
		     SHM_SLOT_TABLE_ADDR_SHFT,
		     addr);
}

void mt6657_write_slot_tbl_size(struct UNI_FWLD_SHM_CTX *ctx, uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_SLOT_TABLE_SIZE_ADDR,
		     SHM_SLOT_TABLE_SIZE_MASK,
		     SHM_SLOT_TABLE_SIZE_SHFT,
		     value);
}

void mt6657_write_slot_num(struct UNI_FWLD_SHM_CTX *ctx, uint16_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_SLOT_NUM_ADDR,
		     SHM_SLOT_NUM_MASK,
		     SHM_SLOT_NUM_SHFT,
		     value);
}

void mt6657_write_slot_size(struct UNI_FWLD_SHM_CTX *ctx, uint16_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_SLOT_SIZE_ADDR,
		     SHM_SLOT_SIZE_MASK,
		     SHM_SLOT_SIZE_SHFT,
		     value);
}

void mt6657_write_slot_rdy_idx(struct UNI_FWLD_SHM_CTX *ctx, uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_SLOT_RDY_IDX_ADDR,
		     SHM_SLOT_RDY_IDX_MASK,
		     SHM_SLOT_RDY_IDX_SHFT,
		     value);
}

void mt6657_write_notif_done_idx(struct UNI_FWLD_SHM_CTX *ctx, uint16_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_NOTIF_DONE_IDX_ADDR,
		     SHM_NOTIF_DONE_IDX_MASK,
		     SHM_NOTIF_DONE_IDX_SHFT,
		     value);
}

void mt6657_write_ctx_info_A_addr(struct UNI_FWLD_SHM_CTX *ctx,
				  uint64_t value)
{
	uint32_t addr;

	addr = (value >> DMA_BITS_OFFSET) & DMA_HIGHER_BITS_MASK;
	SHM_WR_FIELD(ctx,
		     SHM_CTX_INFO_ADDR_A_ADDR + 0x4,
		     SHM_CTX_INFO_ADDR_A_MASK,
		     SHM_CTX_INFO_ADDR_A_SHFT,
		     addr);

	addr = (value & DMA_LOWER_32BITS_MASK);
	SHM_WR_FIELD(ctx,
		     SHM_CTX_INFO_ADDR_A_ADDR,
		     SHM_CTX_INFO_ADDR_A_MASK,
		     SHM_CTX_INFO_ADDR_A_SHFT,
		     addr);
}

void mt6657_write_ctx_info_A_size(struct UNI_FWLD_SHM_CTX *ctx,
				  uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CTX_INFO_SIZE_A_ADDR,
		     SHM_CTX_INFO_SIZE_A_MASK,
		     SHM_CTX_INFO_SIZE_A_SHFT,
		     value);
}

void mt6657_write_ctx_info_B_addr(struct UNI_FWLD_SHM_CTX *ctx,
				  uint64_t value)
{
	uint32_t addr;

	addr = (value >> DMA_BITS_OFFSET) & DMA_HIGHER_BITS_MASK;
	SHM_WR_FIELD(ctx,
		     SHM_CTX_INFO_ADDR_B_ADDR + 0x4,
		     SHM_CTX_INFO_ADDR_B_MASK,
		     SHM_CTX_INFO_ADDR_B_SHFT,
		     addr);

	addr = (value & DMA_LOWER_32BITS_MASK);
	SHM_WR_FIELD(ctx,
		     SHM_CTX_INFO_ADDR_B_ADDR,
		     SHM_CTX_INFO_ADDR_B_MASK,
		     SHM_CTX_INFO_ADDR_B_SHFT,
		     addr);
}

void mt6657_write_ctx_info_B_size(struct UNI_FWLD_SHM_CTX *ctx,
				  uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CTX_INFO_SIZE_B_ADDR,
		     SHM_CTX_INFO_SIZE_B_MASK,
		     SHM_CTX_INFO_SIZE_B_SHFT,
		     value);
}

void mt6657_write_co_dl_radio(struct UNI_FWLD_SHM_CTX *ctx, uint8_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CO_DL_RADIO_ADDR,
		     SHM_CO_DL_RADIO_MASK,
		     SHM_CO_DL_RADIO_SHFT,
		     value);
}

void mt6657_write_co_dl_addr_wf(struct UNI_FWLD_SHM_CTX *ctx,
				uint64_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CO_DL_WF_ADDR_ADDR,
		     SHM_CO_DL_WF_ADDR_MASK,
		     SHM_CO_DL_WF_ADDR_SHFT,
		     value);
}

void mt6657_write_co_dl_size_wf(struct UNI_FWLD_SHM_CTX *ctx,
				uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CO_DL_WF_SZ_ADDR,
		     SHM_CO_DL_WF_SZ_MASK,
		     SHM_CO_DL_WF_SZ_SHFT,
		     value);
}

void mt6657_write_co_dl_addr_bt(struct UNI_FWLD_SHM_CTX *ctx,
				uint64_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CO_DL_BT_ADDR_ADDR,
		     SHM_CO_DL_BT_ADDR_MASK,
		     SHM_CO_DL_BT_ADDR_SHFT,
		     value);
}

void mt6657_write_co_dl_size_bt(struct UNI_FWLD_SHM_CTX *ctx,
				uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CO_DL_BT_SZ_ADDR,
		     SHM_CO_DL_BT_SZ_MASK,
		     SHM_CO_DL_BT_SZ_SHFT,
		     value);
}

void mt6657_write_co_dl_addr_zb(struct UNI_FWLD_SHM_CTX *ctx,
				uint64_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CO_DL_ZB_ADDR_ADDR,
		     SHM_CO_DL_ZB_ADDR_MASK,
		     SHM_CO_DL_ZB_ADDR_SHFT,
		     value);
}

void mt6657_write_co_dl_size_zb(struct UNI_FWLD_SHM_CTX *ctx,
				uint32_t value)
{
	SHM_WR_FIELD(ctx,
		     SHM_CO_DL_ZB_SZ_ADDR,
		     SHM_CO_DL_ZB_SZ_MASK,
		     SHM_CO_DL_ZB_SZ_SHFT,
		     value);
}

void mt6657_read_chip_info(struct UNI_FWLD_SHM_CTX *ctx, uint32_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_CHIP_INFO_ADDR,
		     SHM_CHIP_INFO_MASK,
		     SHM_CHIP_INFO_SHFT,
		     value);
}

void mt6657_read_chip_id(struct UNI_FWLD_SHM_CTX *ctx, uint32_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_CHIP_ID_ADDR,
		     SHM_CHIP_ID_MASK,
		     SHM_CHIP_ID_SHFT,
		     value);
}

void mt6657_read_hw_ver(struct UNI_FWLD_SHM_CTX *ctx, uint32_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_HW_VER_ADDR,
		     SHM_HW_VER_MASK,
		     SHM_HW_VER_SHFT,
		     value);
}

void mt6657_read_fw_ver(struct UNI_FWLD_SHM_CTX *ctx, uint32_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_FW_VER_ADDR,
		     SHM_FW_VER_MASK,
		     SHM_FW_VER_SHFT,
		     value);
}

void mt6657_read_efuse_info(struct UNI_FWLD_SHM_CTX *ctx, uint8_t *buff,
			    uint32_t buff_size)
{
	uint32_t base, size, read = 0;

	base = SHM_EFUSE_INFO_ADDR;
	size = kal_min_t(uint32_t,
			 ALIGN_4(buff_size),
			 ALIGN_4(SHM_EFUSE_INFO_SIZE));
	while (read < size) {
		SHM_RD_FIELD(ctx, base, 0xFFFFFFFF, 0, (buff + read));

		base + 4;
		read += 4;
	}
}

void mt6657_read_slot_done_idx(struct UNI_FWLD_SHM_CTX *ctx, uint32_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_SLOT_DONE_IDX_ADDR,
		     SHM_SLOT_DONE_IDX_MASK,
		     SHM_SLOT_DONE_IDX_SHFT,
		     value);
}

void mt6657_read_msg_done_idx(struct UNI_FWLD_SHM_CTX *ctx, uint16_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_MSG_DONE_IDX_ADDR,
		     SHM_MSG_DONE_IDX_MASK,
		     SHM_MSG_DONE_IDX_SHFT,
		     value);
}

void mt6657_read_notif_idx(struct UNI_FWLD_SHM_CTX *ctx, uint16_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_NOTIF_IDX_ADDR,
		     SHM_NOTIF_IDX_MASK,
		     SHM_NOTIF_IDX_SHFT,
		     value);
}

void mt6657_read_notif_id(struct UNI_FWLD_SHM_CTX *ctx, uint16_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_NOTIF_ID_ADDR,
		     SHM_NOTIF_ID_MASK,
		     SHM_NOTIF_ID_SHFT,
		     value);
}

void mt6657_read_dl_resp(struct UNI_FWLD_SHM_CTX *ctx, uint32_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_DL_RESP_ADDR,
		     SHM_DL_RESP_MASK,
		     SHM_DL_RESP_SHFT,
		     value);
}

void mt6657_read_block_radio(struct UNI_FWLD_SHM_CTX *ctx, uint16_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_DL_BLOCK_RADIO_ADDR,
		     SHM_DL_BLOCK_RADIO_MASK,
		     SHM_DL_BLOCK_RADIO_SHFT,
		     value);
}

void mt6657_read_block_id(struct UNI_FWLD_SHM_CTX *ctx, uint16_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_DL_BLOCK_CODE_ADDR,
		     SHM_DL_BLOCK_CODE_MASK,
		     SHM_DL_BLOCK_CODE_SHFT,
		     value);
}

void mt6657_read_error_code(struct UNI_FWLD_SHM_CTX *ctx, uint16_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_ERROR_CODE_ADDR,
		     SHM_ERROR_CODE_MASK,
		     SHM_ERROR_CODE_SHFT,
		     value);
}

void mt6657_read_sub_error_code(struct UNI_FWLD_SHM_CTX *ctx, uint16_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_SUB_ERROR_CODE_ADDR,
		     SHM_SUB_ERROR_CODE_MASK,
		     SHM_SUB_ERROR_CODE_SHFT,
		     value);
}

void mt6657_read_comm_state(struct UNI_FWLD_SHM_CTX *ctx, uint32_t *value)
{
	SHM_RD_FIELD(ctx,
		     SHM_COMM_STATE_ADDR,
		     SHM_COMM_STATE_MASK,
		     SHM_COMM_STATE_SHFT,
		     value);
}
