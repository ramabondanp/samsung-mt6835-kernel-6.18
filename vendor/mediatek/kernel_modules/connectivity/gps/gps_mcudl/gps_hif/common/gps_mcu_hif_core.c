/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 - 2024 MediaTek Inc.
 */

#include "gps_dl_config.h"
#if GPS_DL_ON_LINUX
#include <asm/io.h>
#else
#include <string.h>
#endif
#include "gps_mcu_hif_shared_struct.h"
#include "gps_mcu_hif_api.h"
#include "gps_mcudl_log.h"

enum gps_mcu_hif_trans gps_mcu_hif_get_ap2mcu_trans(enum gps_mcu_hif_ch hif_ch)
{
	if (hif_ch == GPS_MCU_HIF_CH_DMALESS_MGMT)
		return GPS_MCU_HIF_TRANS_AP2MCU_DMALESS_MGMT;
	else if (hif_ch == GPS_MCU_HIF_CH_DMA_NORMAL)
		return GPS_MCU_HIF_TRANS_AP2MCU_DMA_NORMAL;
	else if (hif_ch == GPS_MCU_HIF_CH_DMA_URGENT)
		return GPS_MCU_HIF_TRANS_AP2MCU_DMA_URGENT;

	return GPS_MCU_HIF_TRANS_NUM;
}

enum gps_mcu_hif_trans gps_mcu_hif_get_mcu2ap_trans(enum gps_mcu_hif_ch hif_ch)
{
	if (hif_ch == GPS_MCU_HIF_CH_DMALESS_MGMT)
		return GPS_MCU_HIF_TRANS_MCU2AP_DMALESS_MGMT;
	else if (hif_ch == GPS_MCU_HIF_CH_DMA_NORMAL)
		return GPS_MCU_HIF_TRANS_MCU2AP_DMA_NORMAL;
	else if (hif_ch == GPS_MCU_HIF_CH_DMA_URGENT)
		return GPS_MCU_HIF_TRANS_MCU2AP_DMA_URGENT;

	return GPS_MCU_HIF_TRANS_NUM;
}

enum gps_mcu_hif_ch gps_mcu_hif_get_trans_hif_ch_dir(enum gps_mcu_hif_trans trans_id, bool *p_is_ap2mcu)
{
	switch (trans_id) {
	case GPS_MCU_HIF_TRANS_AP2MCU_DMALESS_MGMT:
		if (NULL != p_is_ap2mcu)
			*p_is_ap2mcu = true;
		return GPS_MCU_HIF_CH_DMALESS_MGMT;

	case GPS_MCU_HIF_TRANS_MCU2AP_DMALESS_MGMT:
		if (NULL != p_is_ap2mcu)
			*p_is_ap2mcu = false;
		return GPS_MCU_HIF_CH_DMALESS_MGMT;

	case GPS_MCU_HIF_TRANS_AP2MCU_DMA_NORMAL:
		if (NULL != p_is_ap2mcu)
			*p_is_ap2mcu = true;
		return GPS_MCU_HIF_CH_DMA_NORMAL;

	case GPS_MCU_HIF_TRANS_MCU2AP_DMA_NORMAL:
		if (NULL != p_is_ap2mcu)
			*p_is_ap2mcu = false;
		return GPS_MCU_HIF_CH_DMA_NORMAL;

	case GPS_MCU_HIF_TRANS_AP2MCU_DMA_URGENT:
		if (NULL != p_is_ap2mcu)
			*p_is_ap2mcu = true;
		return GPS_MCU_HIF_CH_DMA_URGENT;

	case GPS_MCU_HIF_TRANS_MCU2AP_DMA_URGENT:
		if (NULL != p_is_ap2mcu)
			*p_is_ap2mcu = false;
		return GPS_MCU_HIF_CH_DMA_URGENT;

	default:
		break;
	}

	return GPS_MCU_HIF_CH_NUM;
}

enum gps_mcu_hif_ch gps_mcu_hif_get_trans_hif_ch(enum gps_mcu_hif_trans trans_id)
{
	return gps_mcu_hif_get_trans_hif_ch_dir(trans_id, NULL);
}

bool gps_mcu_hif_is_trans_req_sent(enum gps_mcu_hif_trans trans_id)
{
	const struct gps_mcu_hif_ap2mcu_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return false;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_sent_bitmask);
#else
	bitmask = p_shared->inf.inf.trans_req_sent_bitmask;
#endif
	gps_mcu_hif_unlock();
	return !!(bitmask & (1UL << trans_id));
}

bool gps_mcu_hif_is_trans_req_received(enum gps_mcu_hif_trans trans_id)
{
	const struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return false;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_received_bitmask);
#else
	bitmask = p_shared->inf.inf.trans_req_received_bitmask;
#endif
	gps_mcu_hif_unlock();
	return !!(bitmask & (1UL << trans_id));
}

bool gps_mcu_hif_is_trans_req_finished(enum gps_mcu_hif_trans trans_id)
{
	const struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return false;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_finished_bitmask);
#else
	bitmask = p_shared->inf.inf.trans_req_finished_bitmask;
#endif
	gps_mcu_hif_unlock();
	return !!(bitmask & (1UL << trans_id));
}

void gps_mcu_hif_host_set_trans_req_sent(enum gps_mcu_hif_trans trans_id)
{
	struct gps_mcu_hif_ap2mcu_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_sent_bitmask);
	bitmask |= (1UL << trans_id);
	writel(bitmask, &p_shared->inf.inf.trans_req_sent_bitmask);
#else
	p_shared->inf.inf.trans_req_sent_bitmask |= (1UL << trans_id);
#endif
	gps_mcu_hif_unlock();
}

void gps_mcu_hif_host_clr_trans_req_sent(enum gps_mcu_hif_trans trans_id)
{
	struct gps_mcu_hif_ap2mcu_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_sent_bitmask);
	bitmask &= ~(1UL << trans_id);
	writel(bitmask, &p_shared->inf.inf.trans_req_sent_bitmask);
#else
	p_shared->inf.inf.trans_req_sent_bitmask &= ~(1UL << trans_id);
#endif
	gps_mcu_hif_unlock();
}

void gps_mcu_hif_target_set_trans_req_received(enum gps_mcu_hif_trans trans_id)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_received_bitmask);
	bitmask |= (1UL << trans_id);
	writel(bitmask, &p_shared->inf.inf.trans_req_received_bitmask);
#else
	p_shared->inf.inf.trans_req_received_bitmask |= (1UL << trans_id);
#endif
	gps_mcu_hif_unlock();
}

void gps_mcu_hif_target_clr_trans_req_received(enum gps_mcu_hif_trans trans_id)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_received_bitmask);
	bitmask &= ~(1UL << trans_id);
	writel(bitmask, &p_shared->inf.inf.trans_req_received_bitmask);
#else
	p_shared->inf.inf.trans_req_received_bitmask &= ~(1UL << trans_id);
#endif
	gps_mcu_hif_unlock();
}

void gps_mcu_hif_target_set_trans_req_finished(enum gps_mcu_hif_trans trans_id)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_finished_bitmask);
	bitmask |= (1UL << trans_id);
	writel(bitmask, &p_shared->inf.inf.trans_req_finished_bitmask);
#else
	p_shared->inf.inf.trans_req_finished_bitmask |= (1UL << trans_id);
#endif
	gps_mcu_hif_unlock();
}

void gps_mcu_hif_target_clr_trans_req_finished(enum gps_mcu_hif_trans trans_id)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int bitmask;

	if (!GPS_MCU_HIF_TRANS_IS_VALID(trans_id))
		return;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();
	gps_mcu_hif_lock();
#if GPS_DL_ON_LINUX
	bitmask = readl(&p_shared->inf.inf.trans_req_finished_bitmask);
	bitmask &= ~(1UL << trans_id);
	writel(bitmask, &p_shared->inf.inf.trans_req_finished_bitmask);
#else
	p_shared->inf.inf.trans_req_finished_bitmask &= ~(1UL << trans_id);
#endif
	gps_mcu_hif_unlock();
}

void gps_mcu_hif_host_inf_init(void)
{
	struct gps_mcu_hif_ap2mcu_shared_data *p_shared;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr();
#if GPS_DL_ON_LINUX
	memset_io(&p_shared->inf, 0, sizeof(p_shared->inf));
	writel(0x11111111, &p_shared->inf.inf.pattern0);
#else
	memset(&p_shared->inf, 0, sizeof(p_shared->inf));
	p_shared->inf.inf.pattern0 = 0x11111111;
#endif
}

void gps_mcu_hif_target_inf_init(void)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();

#if GPS_DL_ON_LINUX
	memset_io(&p_shared->inf, 0, sizeof(p_shared->inf));
	writel(0x22222222, &p_shared->inf.inf.pattern0);
#else
	memset(&p_shared->inf, 0, sizeof(p_shared->inf));
	p_shared->inf.inf.pattern0 = 0x22222222;
#endif
}

/* gps_mcu_hif_ds */
void gps_mcu_hif_ds_host_init_ap2mcu_region(void)
{
	struct gps_mcu_hif_ap2mcu_shared_data *p_shared;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr();
	p_shared->inf.inf.dshare_offset = GPS_MCU_HIF_AP2MCU_DSH_REGION_OFFSET;
	p_shared->dsh.dshare.pattern0 = GPS_MCU_HIF_EMI_DSHARE_PATTERN0;
	p_shared->dsh.dshare.length = sizeof(p_shared->dsh.dshare);
	p_shared->dsh.dshare.version = GPS_MCU_HIF_EMI_DSHARE_VERSION;
	p_shared->dsh.dshare.zero = 0;

	p_shared->dsh.dshare.pcie_sleep_status = 0;
	p_shared->dsh.dshare.ap_sleep_status = 0;
	writel(0, &p_shared->dsh.dshare.ap_dvfs_status_bitmask);

	p_shared->dsh.dshare.pattern1 = GPS_MCU_HIF_EMI_DSHARE_PATTERN1;
}

enum gps_mcu_hif_ds_validate_res gps_mcu_hif_ds_validate_ap2mcu_region2(void)
{
	const struct gps_mcu_hif_ap2mcu_shared_data *p_shared;
	const struct gps_mcu_hif_ap2mcu_dshare *p_dsh;
	unsigned int *p_pattern0;
	unsigned int pattern1;
	unsigned int length;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_ptr();
	p_dsh = &p_shared->dsh.dshare;

	if (p_shared->inf.inf.dshare_offset == 0)
		return GPS_MCU_DS_VALID_ERR_NOT_SUPPORT;

	if (p_shared->inf.inf.dshare_offset >= GPS_MCU_HIF_AP2MCU_SHARED_DATA_SIZE)
		return GPS_MCU_DS_VALID_ERR_OFFSET;

	if (p_dsh->pattern0 != GPS_MCU_HIF_EMI_DSHARE_PATTERN0)
		return GPS_MCU_DS_VALID_ERR_PAT0;

	length = p_dsh->length;
	if (length < GPS_MCU_HIF_EMI_DSHARE_MIN_LEN)
		return GPS_MCU_DS_VALID_ERR_LEN;

	if (length > GPS_MCU_HIF_AP2MCU_DSH_REGION_SIZE)
		return GPS_MCU_DS_VALID_ERR_LEN;

	if ((length % 4) != 0)
		return GPS_MCU_DS_VALID_ERR_LEN;

	/* the addr is same, but do not use &p_dsh->pattern0
	 * due to coverity overrun check fail on it
	 */
	p_pattern0 = (unsigned int *)(&p_shared->dsh.reserved);
	pattern1 = *(p_pattern0 + (length / 4 - 1));
	if (pattern1 != GPS_MCU_HIF_EMI_DSHARE_PATTERN1)
		return false;

	return GPS_MCU_DS_VALID_OK;
}

bool gps_mcu_hif_ds_validate_ap2mcu_region(void)
{
	return (GPS_MCU_DS_VALID_OK == gps_mcu_hif_ds_validate_ap2mcu_region2());
}

void gps_mcu_hif_ds_host_set_ap2mcu_pcie_sleep_status(bool sleep)
{
	struct gps_mcu_hif_ap2mcu_shared_data *p_shared;

	if (!gps_mcu_hif_ds_validate_ap2mcu_region())
		return;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr();
	if (sleep)
		p_shared->dsh.dshare.pcie_sleep_status |= 1UL;
	else
		p_shared->dsh.dshare.pcie_sleep_status &= ~1UL;
}

bool gps_mcu_hif_ds_get_ap2mcu_pcie_sleep_status(void)
{
	const struct gps_mcu_hif_ap2mcu_shared_data *p_shared;
	static bool pcie_sleep_last;
	bool pcie_sleep;

	/* if region is broken, use last status
	 * if region is not support, sleep status is always false
	 */
	if (!gps_mcu_hif_ds_validate_ap2mcu_region())
		return pcie_sleep_last;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_ptr();
	pcie_sleep = ((p_shared->dsh.dshare.pcie_sleep_status & 1UL) != 0);
	pcie_sleep_last = pcie_sleep;
	return pcie_sleep;
}

void gps_mcu_hif_ds_host_set_ap2mcu_ap_sleep_status(bool sleep)
{
	struct gps_mcu_hif_ap2mcu_shared_data *p_shared;

	if (!gps_mcu_hif_ds_validate_ap2mcu_region())
		return;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr();
	if (sleep)
		p_shared->dsh.dshare.ap_sleep_status |= 1UL;
	else
		p_shared->dsh.dshare.ap_sleep_status &= ~1UL;
}

bool gps_mcu_hif_ds_get_ap2mcu_ap_sleep_status(void)
{
	const struct gps_mcu_hif_ap2mcu_shared_data *p_shared;

	if (!gps_mcu_hif_ds_validate_ap2mcu_region())
		return false;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_ptr();
	return ((p_shared->dsh.dshare.ap_sleep_status & 1UL) != 0);
}

void gps_mcu_hif_ds_host_set_ap2mcu_ap_dvfs_status_bitmask(unsigned int bitmask)
{
	struct gps_mcu_hif_ap2mcu_shared_data *p_shared;

	if (!gps_mcu_hif_ds_validate_ap2mcu_region()) {
		MDL_LOGI("gps_mcu_hif_ds_validate_ap2mcu_region fail");
		return;
	}

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr();
	p_shared->dsh.dshare.ap_dvfs_status_bitmask = bitmask;
}

/* Returns 0xFFFFFFFF ((unsigned int)-1) when region validate fails,
 * caller must check return value != 0xFFFFFFFF before using the bitmask.
 */
unsigned int gps_mcu_hif_ds_get_ap2mcu_ap_dvfs_status_bitmask(void)
{
	const struct gps_mcu_hif_ap2mcu_shared_data *p_shared;

	if (!gps_mcu_hif_ds_validate_ap2mcu_region())
		return (unsigned int)-1;

	p_shared = gps_mcu_hif_get_ap2mcu_shared_data_ptr();
	return p_shared->dsh.dshare.ap_dvfs_status_bitmask;
}

void gps_mcu_hif_ds_target_init_mcu2ap_region(void)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();
	p_shared->inf.inf.dshare_offset = GPS_MCU_HIF_MCU2AP_DSH_REGION_OFFSET;
	p_shared->dsh.dshare.pattern0 = GPS_MCU_HIF_EMI_DSHARE_PATTERN0;
	p_shared->dsh.dshare.length = sizeof(p_shared->dsh.dshare);
	p_shared->dsh.dshare.version = GPS_MCU_HIF_EMI_DSHARE_VERSION;
	p_shared->dsh.dshare.zero = 0;

	p_shared->dsh.dshare.cldma4_op_ongoing = 0;
	p_shared->dsh.dshare.cldma4_op_pending = 0;

	p_shared->dsh.dshare.pattern1 = GPS_MCU_HIF_EMI_DSHARE_PATTERN1;
}

enum gps_mcu_hif_ds_validate_res gps_mcu_hif_ds_validate_mcu2ap_region2(void)
{
	const struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	const struct gps_mcu_hif_mcu2ap_dshare *p_dsh;
	unsigned int *p_pattern0;
	unsigned int pattern1;
	unsigned int length;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_ptr();
	p_dsh = &p_shared->dsh.dshare;

	if (p_shared->inf.inf.dshare_offset == 0)
		return GPS_MCU_DS_VALID_ERR_NOT_SUPPORT;

	if (p_shared->inf.inf.dshare_offset >= GPS_MCU_HIF_MCU2AP_SHARED_DATA_SIZE)
		return GPS_MCU_DS_VALID_ERR_OFFSET;

	if (p_dsh->pattern0 != GPS_MCU_HIF_EMI_DSHARE_PATTERN0)
		return GPS_MCU_DS_VALID_ERR_PAT0;

	length = p_dsh->length;
	if (length < GPS_MCU_HIF_EMI_DSHARE_MIN_LEN)
		return GPS_MCU_DS_VALID_ERR_LEN;

	if (length > GPS_MCU_HIF_MCU2AP_DSH_REGION_SIZE)
		return GPS_MCU_DS_VALID_ERR_LEN;

	if ((length % 4) != 0)
		return GPS_MCU_DS_VALID_ERR_LEN;

	/* the addr is same, but do not use &p_dsh->pattern0
	 * due to coverity overrun check fail on it
	 */
	p_pattern0 = (unsigned int *)(&p_shared->dsh.reserved);
	pattern1 = *(p_pattern0 + (length / 4 - 1));
	if (pattern1 != GPS_MCU_HIF_EMI_DSHARE_PATTERN1)
		return GPS_MCU_DS_VALID_ERR_PAT1;

	return GPS_MCU_DS_VALID_OK;
}

bool gps_mcu_hif_ds_validate_mcu2ap_region(void)
{
	return (GPS_MCU_DS_VALID_OK == gps_mcu_hif_ds_validate_mcu2ap_region2());
}

bool gps_mcu_hif_ds_get_mcu2ap_cldma4_op_ongoing_status(void)
{
	const struct gps_mcu_hif_mcu2ap_shared_data *p_shared;

	if (!gps_mcu_hif_ds_validate_mcu2ap_region())
		return false;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_ptr();
	return ((p_shared->dsh.dshare.cldma4_op_ongoing & 1UL) != 0);
}

void gps_mcu_hif_ds_target_set_mcu2ap_cldma4_op_ongoing_status(bool ongoing)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int status;

	if (!gps_mcu_hif_ds_validate_mcu2ap_region())
		return;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();
	status = p_shared->dsh.dshare.cldma4_op_ongoing;
	if (ongoing)
		status |= 1UL;
	else
		status &= ~1UL;
	p_shared->dsh.dshare.cldma4_op_ongoing = status;
}

bool gps_mcu_hif_ds_get_mcu2ap_cldma4_op_pending_status(void)
{
	const struct gps_mcu_hif_mcu2ap_shared_data *p_shared;

	if (!gps_mcu_hif_ds_validate_mcu2ap_region())
		return false;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_ptr();
	return ((p_shared->dsh.dshare.cldma4_op_pending & 1UL) != 0);
}

void gps_mcu_hif_ds_target_set_mcu2ap_cldma4_op_pending_status(bool pending)
{
	struct gps_mcu_hif_mcu2ap_shared_data *p_shared;
	unsigned int status;

	if (!gps_mcu_hif_ds_validate_mcu2ap_region())
		return;

	p_shared = gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr();
	status = p_shared->dsh.dshare.cldma4_op_pending;
	if (pending)
		status |= 1UL;
	else
		status &= ~1UL;
	p_shared->dsh.dshare.cldma4_op_pending = status;
}

