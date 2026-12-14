/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include "gps_dl_config.h"

#if GPS_DL_ON_LINUX
/* For sizeof_field */
#include <linux/kernel.h>
#endif
#include "gps_mcudl_emi_layout.h"
#include "gps_mcudl_emi_layout_soc721b.h"

struct gps_mcudl_emi_layout_soc721b {
	unsigned char mcu_bin[0x024000];    /*0xF000_0000 ~ 0xF002_4000, 144KB*/
	unsigned char gps_bin[0x032000];    /*0xF002_4000 ~ 0xF005_6000, 200KB*/
	unsigned char dsp_bin[0x0B2000];    /*0xF005_6000 ~ 0xF010_8000, 712KB*/
	unsigned char mnl_bin[0x320000];    /*0xF010_8000 ~ 0xF042_8000, 3200KB*/
	unsigned char mpe_bin[0x0];         /*0xF042_8000 ~ 0xF042_8000, 0KB*/
	unsigned char mcu_ro_rsv[0x8000];   /*0xF042_8000 ~ 0xF043_0000, 32KB*/

	unsigned char mcu_gps_rw[0x09E000]; /*0xF043_0000 ~ 0xF04C_E000, 632KB*/
	unsigned char scp_batch[0x04B000];  /*0xF04C_E000 ~ 0xF051_9000, 300KB*/
	unsigned char soc721a_new[0x012000];/*0xF051_9000 ~ 0xF052_B000, 72KB*/
	unsigned char mcu_rw_rsv[0x005000]; /*0xF052_B000 ~ 0xF053_0000, 20KB*/

	unsigned char mcu_share[0x040000];  /*0xF053_0000 ~ 0xF057_0000, 256KB*/
	unsigned char gps_legacy[0x0CD000]; /*0xF057_0000 ~ 0xF063_D000, 820KB*/
	unsigned char gps_nv_emi[0x0C0000]; /*0xF063_D000 ~ 0xF06F_D000, 768KB*/
	unsigned char gps_ap2mcu[0x008000]; /*0xF06F_D000 ~ 0xF070_5000, 32KB*/
	unsigned char gps_mcu2ap[0x008000]; /*0xF070_5000 ~ 0xF070_D000, 32KB*/
	unsigned char gps_hif_rw[0x003000]; /*0xF070_D000 ~ 0xF071_0000, 12KB*/
};

#define GDL_EMI_REGION_ITEM(_field) { \
	.offset = offsetof(struct gps_mcudl_emi_layout_soc721b, _field), \
	.length = sizeof_field(struct gps_mcudl_emi_layout_soc721b, _field), \
	.valid = true, \
}

const
struct gps_mcudl_emi_region_item c_gps_mcudl_emi_region_list_soc721b[GDL_EMI_REGION_CNT] = {
	[GDL_EMI_REGION_MCU_BIN] = GDL_EMI_REGION_ITEM(mcu_bin),
	[GDL_EMI_REGION_GPS_BIN] = GDL_EMI_REGION_ITEM(gps_bin),
	[GDL_EMI_REGION_DSP_BIN] = GDL_EMI_REGION_ITEM(dsp_bin),
	[GDL_EMI_REGION_MNL_BIN] = GDL_EMI_REGION_ITEM(mnl_bin),

	[GDL_EMI_REGION_LEGACY]  = GDL_EMI_REGION_ITEM(gps_legacy),
	[GDL_EMI_REGION_NVEMI]   = GDL_EMI_REGION_ITEM(gps_nv_emi),
	[GDL_EMI_REGION_AP2MCU]  = GDL_EMI_REGION_ITEM(gps_ap2mcu),
	[GDL_EMI_REGION_MCU2AP]  = GDL_EMI_REGION_ITEM(gps_mcu2ap),
};

const unsigned int c_gps_mcudl_emi_layout_size_soc721b = sizeof(struct gps_mcudl_emi_layout_soc721b);
