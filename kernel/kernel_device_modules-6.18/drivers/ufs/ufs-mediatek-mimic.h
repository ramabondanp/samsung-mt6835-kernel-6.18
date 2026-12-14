/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2023 MediaTek Inc.
 */
#ifndef _UFS_MEDIATEK_MIMIC_
#define _UFS_MEDIATEK_MIMIC_

#include <linux/types.h>
#include <ufs/ufshcd.h>

#include "ufs-mediatek.h"

/* UIC layer error flags */
enum {
	UFSM_UIC_DL_PA_INIT_ERROR = (1 << 0), /* Data link layer error */
	UFSM_UIC_DL_NAC_RECEIVED_ERROR = (1 << 1), /* Data link layer error */
	UFSM_UIC_DL_TCx_REPLAY_ERROR = (1 << 2), /* Data link layer error */
	UFSM_UIC_NL_ERROR = (1 << 3), /* Network layer error */
	UFSM_UIC_TL_ERROR = (1 << 4), /* Transport Layer error */
	UFSM_UIC_DME_ERROR = (1 << 5), /* DME error */
	UFSM_UIC_PA_GENERIC_ERROR = (1 << 6), /* Generic PA error */
};

/* Error handling flags */
enum {
	UFSM_EH_IN_PROGRESS = (1 << 0),
};

#define ufsm_eh_in_progress(h) \
	((h)->eh_flags & UFSM_EH_IN_PROGRESS)

int ufsm_wait_for_pending_cmds(struct ufs_hba *hba,
				 u64 wait_timeout_us);

void ufsm_disable_intr(struct ufs_hba *hba, u32 intrs);

void ufsm_schedule_eh_work(struct ufs_hba *hba);

// TODO:remove
void ufsm_pm_qos_update(struct ufs_hba *hba, bool on);

/**
 * ufshcd_upiu_wlun_to_scsi_wlun - maps UPIU W-LUN id to SCSI W-LUN ID
 * @upiu_wlun_id: UPIU W-LUN id
 *
 * Returns SCSI W-LUN id
 */
static inline u16 ufshcd_upiu_wlun_to_scsi_wlun(u8 upiu_wlun_id)
{
	return (upiu_wlun_id & ~UFS_UPIU_WLUN_ID) | SCSI_W_LUN_BASE;
}

static inline const void *ufs_mtk_get_boot_property(struct device_node *np,
	const char *name, int *lenp)
{
	struct device_node *boot_node = NULL;

	boot_node = of_parse_phandle(np, "bootmode", 0);
	if (!boot_node)
		return NULL;
	return of_get_property(boot_node, name, lenp);
}

int ufshcd_read_desc_param(struct ufs_hba *hba,
			   enum desc_idn desc_id,
			   int desc_index,
			   u8 param_offset,
			   u8 *param_read_buf,
			   u8 param_size);

int ufshcd_query_flag(struct ufs_hba *hba, enum query_opcode opcode,
	enum flag_idn idn, u8 index, bool *flag_res);

#endif /* _UFS_MEDIATEK_MIMIC_ */
