// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/limits.h>
#include "pkvm_isp_hyp.h"
#include "isp_sec_api.h"
#include "isp_sec_platform.h"
#include <pkvm_sys.h>
#include <pkvm_trustzone.h>

#undef PFX
#define PFX "[isp_plat]"

static uint64_t camsys_sec_readio(uint32_t tag, uint32_t addr)
{
#undef FUNC
#define FUNC "[camsys_sec_readio] "

	int ret = TZ_RESULT_SUCCESS, val = 0;

	SECIO_READ(tag, addr, &val);

	if (ret != TZ_RESULT_SUCCESS) {
		CAMSYS_SEC_LOG("SECIO_READ fail, ret/tag/addr/val:", ret, tag, addr, val);
	}

	return val;
}

static TZ_RESULT camsys_sec_writeio(uint32_t tag, uint32_t addr, uint32_t val)
{
	TZ_RESULT ret = TZ_RESULT_SUCCESS;

	ret = SECIO_WRITE(tag, addr, val);

	if (ret != TZ_RESULT_SUCCESS) {
		CAMSYS_SEC_LOG("SECIO_WRITE fail, ret/tag/addr/val:", ret, tag, addr, val);
	}
	return ret;
}

static int register_dump(uint64_t cam, uint64_t camsv)
{
#undef FUNC
#define FUNC "[register_dump] "

	uint32_t SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_A;
	uint32_t SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_A;
	uint32_t SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_A;
	uint32_t SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_A;
	uint32_t SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_A;
	uint32_t SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_A;
	uint32_t SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_A;
	uint32_t SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_A;
	uint32_t SECIO_CAMSV = SECIO_ISP_CAMSV_A;
	int j = 0;

	CAMSYS_SEC_LOG("++");

	if (cam) {
		switch (cam - 1) {
		case CAMA:
			SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_A;
			SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_A;
			SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_A;
			SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_A;
			SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_A;
			SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_A;
			SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_A;
			SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_A;
			break;
		case CAMB:
			SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_B;
			SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_B;
			SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_B;
			SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_B;
			SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_B;
			SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_B;
			SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_B;
			SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_B;
			break;
		case CAMC:
			SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_C;
			SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_C;
			SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_C;
			SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_C;
			SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_C;
			SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_C;
			SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_C;
			SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_C;
			break;
		default:
			CAMSYS_SEC_LOG("cam invalid! cam:", cam);
			return -1;
		}
		CAMSYS_SEC_LOG("cam_id:", cam);

		CAMSYS_SEC_LOG("CID camctl/camctl2/camctl3/camctl4 :",
					(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMCTL_ROOT_CID),
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMCTL2_ROOT_CID),
					(unsigned int)camsys_sec_readio(SECIO_ROOT3, CAMCTL3_ROOT_CID),
					(unsigned int)camsys_sec_readio(SECIO_ROOT4, CAMCTL3_ROOT_CID));
		CAMSYS_SEC_LOG("STAT_PROT_EN camctl/camctl2/camctl4:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMCTL_ROOT_STAT_PROT_EN),
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMCTL2_ROOT_STAT_PROT_EN),
					(unsigned int)camsys_sec_readio(SECIO_ROOT4, CAMCTL4_ROOT_STAT_PROT_EN));
		CAMSYS_SEC_LOG("RAWDMA SECURE CTRL:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMRAWDMA_ROOT_SECURE_CTRL));
		CAMSYS_SEC_LOG("RAWDMA SECURE_0/1:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMRAWDMA_ROOT_SECURE_REGISTER_0),
					(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMRAWDMA_ROOT_SECURE_REGISTER_1));
		CAMSYS_SEC_LOG("RAWDMA DOMAIN 1/2/10/13:",
				(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_1),
				(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_2),
				(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_10),
				(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_13));
		CAMSYS_SEC_LOG("YUVDMA SECURE CTRL:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMYUVDMA_ROOT_SECURE_CTRL));

		CAMSYS_SEC_LOG("YUVDMA SECURE_0:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMYUVDMA_ROOT_SECURE_REGISTER_0));
		CAMSYS_SEC_LOG("YUVDMA DOMAIN 0/1/2/3:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_0),
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_1),
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_2),
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_3));
		CAMSYS_SEC_LOG("YUVDMA DOMAIN 4:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_4));
		CAMSYS_SEC_LOG("RAW_SEL_SECURE_LOCK:",
					(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMCTL_ROOT_RAW_SEL_SECURE_LOCK));
		CAMSYS_SEC_LOG("CAMCTL DL_EN:",
					(unsigned int)camsys_sec_readio(SECIO_CAM_CTL, CAMCTL_TIF_DL_EN),
					(unsigned int)camsys_sec_readio(SECIO_CAM_CTL, CAMCTL_OTR_DL_EN));
		CAMSYS_SEC_LOG("CAMCTL2/4/5 DL_EN:",
					(unsigned int)camsys_sec_readio(SECIO_CAM_CTL2, CAMCTL2_TIF_DL_EN),
					(unsigned int)camsys_sec_readio(SECIO_CAM_CTL3, CAMCTL4_TIF_DL_EN),
					(unsigned int)camsys_sec_readio(SECIO_CAM_CTL4, CAMCTL5_TIF_DL_EN));
	}
	// Camsv
	if (camsv) {
		switch (camsv - 1) {
		case CAMA:
			SECIO_CAMSV = SECIO_ISP_CAMSV_A;
			break;
		case CAMB:
			SECIO_CAMSV = SECIO_ISP_CAMSV_B;
			break;
		case CAMC:
			SECIO_CAMSV = SECIO_ISP_CAMSV_C;
			break;
		default:
			CAMSYS_SEC_LOG("camsv invalid! camsv:", (unsigned int)camsv);
			return -1;
		}
		CAMSYS_SEC_LOG("camsv_id:", (unsigned int)camsv);

		CAMSYS_SEC_LOG("CAMSVCENTRAL_ROOT_CAMSV_CID:",
			(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSVCENTRAL_ROOT_CAMSV_CID));

		uint64_t offset = CAMSVCENTRAL_ROOT_RAWA_CID + (camsv - 1) * 4;

		if (offset > U32_MAX) {
			CAMSYS_SEC_LOG("offset overflow, invalid access:", offset);
		}  else {
			CAMSYS_SEC_LOG("CAMSVCENTRAL_ROOT_CAMSV_CID:",
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, (unsigned int)offset));
		}

		for (j = 0; j < 0x1C; j += 0x10) {
			CAMSYS_SEC_LOG("CAMSV_DMA_SHIFT_:", 0x0 + j);
			CAMSYS_SEC_LOG("CAMSV_DMA:",
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + j),
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + (j + 0x4)),
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + (j + 0x8)),
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + (j + 0xC)));
		}
		for (j = 0; j < 0x1C; j += 0x10) {
			CAMSYS_SEC_LOG("CAMSV_DMA_SHIFT_:", 0x40 + (j * 4));
			CAMSYS_SEC_LOG("CAMSV_DMA:",
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x40 + j),
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x40 + (j + 0x4)),
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x40 + (j + 0x8)),
				(unsigned int)camsys_sec_readio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x40 + (j + 0xC)));
		}
	}
	CAMSYS_SEC_LOG("--");

	return 0;
}

int isp_sec_streamOn_platform(uint64_t without_tg, uint64_t CamModule)
{
#undef FUNC
#define FUNC "[isp_sec_streamOn_platform] "

	uint32_t SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_A;
	int ret = 0;

	CAMSYS_SEC_LOG("++ without_tg/CamModule:", without_tg, CamModule);

	REG_R_CAMCTL_ROOT_RAW_SEL_SECURE_LOCK  hsf_raw_sel_lock;
	//fill raw_sel secure lock
	if (without_tg) {
		//only accept data from rawi_r5
		hsf_raw_sel_lock.Raw = 0x41;
	} else {
		//only accept data from tg
		hsf_raw_sel_lock.Raw = 0x1;
	}
	switch (CamModule) {
	case CAMA:
		SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_A;
		break;
	case CAMB:
		SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_B;
		break;
	case CAMC:
		SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_C;
		break;
	default:
		CAMSYS_SEC_LOG("CamModule invalid! CamModule:", CamModule);
		return -1;
	}

	//set correct raw_sel secure lock
	ret |= camsys_sec_writeio(SECIO_ROOT1, CAMCTL_ROOT_RAW_SEL_SECURE_LOCK, hsf_raw_sel_lock.Raw);
	CAMSYS_SEC_LOG("RAW_SEL_LOCK:",
		(unsigned int)camsys_sec_readio(SECIO_ROOT1, CAMCTL_ROOT_RAW_SEL_SECURE_LOCK));
	if(ret)
		CAMSYS_SEC_LOG("Fail!");
	else
		CAMSYS_SEC_LOG("Success!");

	return ret;
}

int isp_sec_slc_config_platform(uint64_t CamModule, uint64_t portID, uint64_t with_discard, uint64_t En)
{
#undef FUNC
#define FUNC "[isp_sec_slc_config_platform] "

	uint32_t SECIO_CAMCTL5 = SECIO_ISP_CAMCTL5_CAM_A;
	uint32_t SECIO_CAMCTL6 = SECIO_ISP_CAMCTL6_CAM_A;
	int ret = 0;

	CAMSYS_SEC_LOG("+ portID/with_discard/En:", portID, with_discard, En);

	switch (CamModule) {
	case CAMA:
		SECIO_CAMCTL5 = SECIO_ISP_CAMCTL5_CAM_A;
		SECIO_CAMCTL6 = SECIO_ISP_CAMCTL6_CAM_A;
		break;
	case CAMB:
		SECIO_CAMCTL5 = SECIO_ISP_CAMCTL5_CAM_B;
		SECIO_CAMCTL6 = SECIO_ISP_CAMCTL6_CAM_B;
		break;
	case CAMC:
		SECIO_CAMCTL5 = SECIO_ISP_CAMCTL5_CAM_C;
		SECIO_CAMCTL6 = SECIO_ISP_CAMCTL6_CAM_C;
		break;
	default:
		CAMSYS_SEC_LOG("CamModule invalid! CamModule:", CamModule);
		return -1;
	}
	if (portID >= SLC_PORT_END) {
		CAMSYS_SEC_LOG("portID invalid! portID:", portID);
		return -1;
	}

	//set slc config
	if(En) {
		if(portID == SLC_PORT_RAWI_R2) {
			REG_R_CAMRAWDMATOP_ISC_GID9_REGISTER_2  hsf_rawdmatop_isc_gid9_2 = {0};
			REG_R_CAMRAWDMATOP_AXSLC_REGISTER_1     hsf_rawdmatop_axslc_1 = {0};
			// CAMRAWDMATOP_ISC_GID9_REGISTER_2[8:0]
			CAMSYS_W_FLD(hsf_rawdmatop_isc_gid9_2, CAMRAWDMATOP_RAWI_R2_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_rawdmatop_isc_gid9_2, CAMRAWDMATOP_RAWI_R2_SLC_BID, (with_discard ? 1 : 0));
			// CAMRAWDMATOP_AXSLC_REGISTER_1[4:0]
			CAMSYS_W_FLD(hsf_rawdmatop_axslc_1, CAMRAWDMATOP_RAWI_R2_AXSLC, 0x12);

			ret |= camsys_sec_writeio(SECIO_CAMCTL5, CAMRAWDMATOP_ISC_GID9_REGISTER_2, hsf_rawdmatop_isc_gid9_2.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL5, CAMRAWDMATOP_AXSLC_REGISTER_1, hsf_rawdmatop_axslc_1.Raw);

			CAMSYS_SEC_LOG("GID9_2/AXSLC_1:",
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL5, CAMRAWDMATOP_ISC_GID9_REGISTER_2),
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL5, CAMRAWDMATOP_AXSLC_REGISTER_1));
		} else if (portID == SLC_PORT_RAWI_R5) {
			REG_R_CAMRAWDMATOP_ISC_GID9_REGISTER_3  hsf_rawdmatop_isc_gid9_3 = {0};
			REG_R_CAMRAWDMATOP_AXSLC_REGISTER_2     hsf_rawdmatop_axslc_2 = {0};
			// CAMRAWDMATOP_ISC_GID9_REGISTER_3[17:9]
			CAMSYS_W_FLD(hsf_rawdmatop_isc_gid9_3, CAMRAWDMATOP_RAWI_R5_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_rawdmatop_isc_gid9_3, CAMRAWDMATOP_RAWI_R5_SLC_BID, (with_discard ? 1 : 0));
			// CAMRAWDMATOP_AXSLC_REGISTER_2[4:0]
			CAMSYS_W_FLD(hsf_rawdmatop_axslc_2, CAMRAWDMATOP_RAWI_R5_AXSLC, 0x12);

			ret |= camsys_sec_writeio(SECIO_CAMCTL5, CAMRAWDMATOP_ISC_GID9_REGISTER_3, hsf_rawdmatop_isc_gid9_3.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL5, CAMRAWDMATOP_AXSLC_REGISTER_2, hsf_rawdmatop_axslc_2.Raw);

			CAMSYS_SEC_LOG("GID9_3/AXSLC_2:",
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL5, CAMRAWDMATOP_ISC_GID9_REGISTER_3),
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL5, CAMRAWDMATOP_AXSLC_REGISTER_2));
		} else if (portID == SLC_PORT_YUVO){
			REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_1  hsf_yuvdmatop_isc_gid9_1 = {0};
			REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_2  hsf_yuvdmatop_isc_gid9_2 = {0};
			REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_3  hsf_yuvdmatop_isc_gid9_3 = {0};
			REG_R_CAMYUVDMATOP_ISC_GID9_REGISTER_5  hsf_yuvdmatop_isc_gid9_5 = {0};
			REG_R_CAMYUVDMATOP_AXSLC_REGISTER_1     hsf_yuvdmatop_axslc_1 = {0};
			REG_R_CAMYUVDMATOP_AXSLC_REGISTER_2     hsf_yuvdmatop_axslc_2 = {0};
			REG_R_CAMYUVDMATOP_AXSLC_REGISTER_4     hsf_yuvdmatop_axslc_4 = {0};
			// GID/BID
			// CAMYUVDMATOP_ISC_GID9_REGISTER_1[26:19]
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_1, CAMYUVDMATOP_YUVBO_R3_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_1, CAMYUVDMATOP_YUVBO_R3_SLC_BID, (with_discard ? 1 : 0));
			// CAMYUVDMATOP_ISC_GID9_REGISTER_1[17:9]
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_1, CAMYUVDMATOP_YUVO_R3_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_1, CAMYUVDMATOP_YUVO_R3_SLC_BID, (with_discard ? 1 : 0));
			// CAMYUVDMATOP_ISC_GID9_REGISTER_2[17:9]
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_2, CAMYUVDMATOP_YUVDO_R3_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_2, CAMYUVDMATOP_YUVDO_R3_SLC_BID, (with_discard ? 1 : 0));
			// CAMYUVDMATOP_ISC_GID9_REGISTER_2[8:0]
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_2, CAMYUVDMATOP_YUVCO_R3_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_2, CAMYUVDMATOP_YUVCO_R3_SLC_BID, (with_discard ? 1 : 0));
			// CAMYUVDMATOP_ISC_GID9_REGISTER_3[26:18]
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_3, CAMYUVDMATOP_YUVBO_R4_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_3, CAMYUVDMATOP_YUVBO_R4_SLC_BID, (with_discard ? 1 : 0));
			// CAMYUVDMATOP_ISC_GID9_REGISTER_3[17:9]
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_3, CAMYUVDMATOP_YUVO_R4_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_3, CAMYUVDMATOP_YUVO_R4_SLC_BID, (with_discard ? 1 : 0));
			// CAMYUVDMATOP_ISC_GID9_REGISTER_5[26:18]
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_5, CAMYUVDMATOP_DRZS4NO_R3_SLC_GID, 44);
			CAMSYS_W_FLD(hsf_yuvdmatop_isc_gid9_5, CAMYUVDMATOP_DRZS4NO_R3_SLC_BID, (with_discard ? 1 : 0));
			// AXSLC
			// CAMYUVDMATOP_AXSLC_REGISTER_1
			CAMSYS_W_FLD(hsf_yuvdmatop_axslc_1, CAMYUVDMATOP_YUVO_R3_AXSLC, 0x6);
			CAMSYS_W_FLD(hsf_yuvdmatop_axslc_1, CAMYUVDMATOP_YUVBO_R3_AXSLC, 0x6);
			CAMSYS_W_FLD(hsf_yuvdmatop_axslc_1, CAMYUVDMATOP_YUVCO_R3_AXSLC, 0x6);
			CAMSYS_W_FLD(hsf_yuvdmatop_axslc_1, CAMYUVDMATOP_YUVDO_R3_AXSLC, 0x6);
			// CAMYUVDMATOP_AXSLC_REGISTER_2
			CAMSYS_W_FLD(hsf_yuvdmatop_axslc_2, CAMYUVDMATOP_YUVO_R4_AXSLC, 0x6);
			CAMSYS_W_FLD(hsf_yuvdmatop_axslc_2, CAMYUVDMATOP_YUVBO_R4_AXSLC, 0x6);
			// CAMYUVDMATOP_AXSLC_REGISTER_4
			CAMSYS_W_FLD(hsf_yuvdmatop_axslc_4, CAMYUVDMATOP_DRZS4NO_R3_AXSLC, 0x6);

			ret |= camsys_sec_writeio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_1, hsf_yuvdmatop_isc_gid9_1.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_2, hsf_yuvdmatop_isc_gid9_2.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_3, hsf_yuvdmatop_isc_gid9_3.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_5, hsf_yuvdmatop_isc_gid9_5.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL6, CAMYUVDMATOP_AXSLC_REGISTER_1, hsf_yuvdmatop_axslc_1.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL6, CAMYUVDMATOP_AXSLC_REGISTER_2, hsf_yuvdmatop_axslc_2.Raw);
			ret |= camsys_sec_writeio(SECIO_CAMCTL6, CAMYUVDMATOP_AXSLC_REGISTER_4, hsf_yuvdmatop_axslc_4.Raw);

			CAMSYS_SEC_LOG("GID9_1/2/3/5:",
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_1),
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_2),
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_3),
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL6, CAMYUVDMATOP_ISC_GID9_REGISTER_5));
			CAMSYS_SEC_LOG("AXSLC_1/2/4:",
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL6, CAMRAWDMATOP_AXSLC_REGISTER_1),
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL6, CAMYUVDMATOP_AXSLC_REGISTER_2),
				(unsigned int)camsys_sec_readio(SECIO_CAMCTL6, CAMYUVDMATOP_AXSLC_REGISTER_4));
		}
	}
	if(ret)
		CAMSYS_SEC_LOG("Fail!");
	else
		CAMSYS_SEC_LOG("Success!");

	return ret;
}

int isp_sec_configCam_platform(uint64_t bSecure, uint64_t CamModule)
{
#undef FUNC
#define FUNC "[isp_sec_configCam_platform] "

	uint32_t SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_A;
	uint32_t SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_A;
	uint32_t SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_A;
	uint32_t SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_A;
	uint32_t SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_A;
	uint32_t SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_A;
	uint32_t SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_A;
	uint32_t SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_A;
	int ret = 0, i = 0;

	CAMSYS_SEC_LOG("+ Secure/CamModule:", bSecure, CamModule);

	REG_R_CAMCTL_ROOT_CID                  hsf_camctl_cid;
	REG_R_CAMCTL3_ROOT_CID                 hsf_camctl3_cid;
	REG_R_CAMCTL2_ROOT_CID                 hsf_camctl2_cid;
	REG_R_CAMCTL4_ROOT_CID                 hsf_camctl4_cid;
	REG_R_CAMCTL_ROOT_STAT_PROT_EN         hsf_camctl_prot;
	REG_R_CAMCTL2_ROOT_STAT_PROT_EN        hsf_camctl2_prot;
	REG_R_CAMCTL4_ROOT_STAT_PROT_EN        hsf_camctl4_prot;
	REG_R_CAMCTL_ROOT_RAW_SEL_SECURE_LOCK  hsf_raw_sel_lock;

	REG_R_CAMRAWDMA_ROOT_SECURE_CTRL       hsf_raw_sec_ctrl;
	REG_R_CAMYUVDMA_ROOT_SECURE_CTRL       hsf_yuv_sec_ctrl;
	REG_R_CQDMA_ROOT_SECURE_CTRL           hsf_cq_sec_ctrl;

	REG_R_CAMRAWDMA_ROOT_SECURE_REGISTER_0 hsf_sec_0;
	REG_R_CAMRAWDMA_ROOT_SECURE_REGISTER_1 hsf_sec_1;
	REG_R_CAMYUVDMA_ROOT_SECURE_REGISTER_0 hsf_yuv_sec_0;

	REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_1  hsf_dom_1;
	REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_2  hsf_dom_2;
	REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_10 hsf_dom_10;
	REG_R_CAMRAWDMA_ROOT_DOMAIN_REGISTER_13 hsf_dom_13;
	REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_0  hsf_yuv_dom_0;
	REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_1  hsf_yuv_dom_1;
	REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_2  hsf_yuv_dom_2;
	REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_3  hsf_yuv_dom_3;
	REG_R_CAMYUVDMA_ROOT_DOMAIN_REGISTER_4  hsf_yuv_dom_4;

	REG_R_CAMCTL_TIF_DL_EN                 hsf_camctl_tif_dl_en;
	REG_R_CAMCTL_OTR_DL_EN                 hsf_camctl_otr_dl_en;
	REG_R_CAMCTL2_TIF_DL_EN                hsf_camctl2_tif_dl_en;
	REG_R_CAMCTL4_TIF_DL_EN                hsf_camctl4_tif_dl_en;
	REG_R_CAMCTL5_TIF_DL_EN                hsf_camctl5_tif_dl_en;

	for(i = 0; i < SEC_CAM_MAX; i++) {
		if (CamModule & ((uint64_t)1 << i)) {
			switch (i){
			case SEC_CAM_A:
				SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_A;
				SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_A;
				SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_A;
				SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_A;
				SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_A;
				SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_A;
				SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_A;
				SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_A;
				break;
			case SEC_CAM_B:
				SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_B;
				SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_B;
				SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_B;
				SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_B;
				SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_B;
				SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_B;
				SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_B;
				SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_B;
				break;
			case SEC_CAM_C:
				SECIO_ROOT1 = SECIO_ISP_CAM_ROOT1_C;
				SECIO_ROOT2 = SECIO_ISP_CAM_ROOT2_C;
				SECIO_ROOT3 = SECIO_ISP_CAM_ROOT3_C;
				SECIO_ROOT4 = SECIO_ISP_CAM_ROOT4_C;
				SECIO_CAM_CTL = SECIO_ISP_CAMCTL_CAM_C;
				SECIO_CAM_CTL2 = SECIO_ISP_CAMCTL2_CAM_C;
				SECIO_CAM_CTL3 = SECIO_ISP_CAMCTL3_CAM_C;
				SECIO_CAM_CTL4 = SECIO_ISP_CAMCTL4_CAM_C;
				break;
			default:
				CAMSYS_SEC_LOG("CamModule invalid! CamModule:", CamModule);
				return -1;
			}
			if (bSecure) {
				//set cid
				hsf_camctl_cid.Raw =        CAMCTL_ROOT_CID_VALUE;
				hsf_camctl3_cid.Raw =       CAMCTL3_ROOT_CID_VALUE;
				hsf_camctl2_cid.Raw =       CAMCTL2_ROOT_CID_VALUE;
				hsf_camctl4_cid.Raw =       CAMCTL4_ROOT_CID_VALUE;
				//set statistic dma protetion
				hsf_camctl_prot.Raw =       CAMCTL_ROOT_PROT_VALUE;
				hsf_camctl2_prot.Raw =      CAMCTL2_ROOT_PROT_VALUE;
				hsf_camctl4_prot.Raw =      CAMCTL4_ROOT_PROT_VALUE;
				//set dma secure ctrl (local sid)
				hsf_raw_sec_ctrl.Raw =      RAW_ROOT_SECURE_CTRL_VALUE;
				hsf_yuv_sec_ctrl.Raw =      YUV_ROOT_SECURE_CTRL_VALUE;
				hsf_cq_sec_ctrl.Raw =       CQ_ROOT_SECURE_CTRL_VALUE;
				//set gsecure value
				hsf_sec_0.Raw =             RAW_SECURE_VALUE_0;
				hsf_sec_1.Raw =             RAW_SECURE_VALUE_1;
				hsf_yuv_sec_0.Raw =         YUV_SECURE_VALUE_0;
				//set raw gdomain value
				hsf_dom_1.Raw =             RAW_DOMAIN_VALUE_1;
				hsf_dom_2.Raw =             RAW_DOMAIN_VALUE_2;
				hsf_dom_10.Raw =            RAW_DOMAIN_VALUE_10;
				hsf_dom_13.Raw =            RAW_DOMAIN_VALUE_13;
				//set yuv gdomain value
				hsf_yuv_dom_0.Raw =         YUV_DOMAIN_VALUE_0;
				hsf_yuv_dom_1.Raw =         YUV_DOMAIN_VALUE_1;
				hsf_yuv_dom_2.Raw =         YUV_DOMAIN_VALUE_2;
				hsf_yuv_dom_3.Raw =         YUV_DOMAIN_VALUE_3;
				hsf_yuv_dom_4.Raw =         YUV_DOMAIN_VALUE_4;
				//set dl_en
				hsf_camctl_tif_dl_en.Raw =  CAMCTL_TIF_DL_EN_VALUE;
				hsf_camctl_otr_dl_en.Raw =  CAMCTL_OTR_DL_EN_VALUE;
				hsf_camctl2_tif_dl_en.Raw = CAMCTL2_TIF_DL_EN_VALUE;
				hsf_camctl4_tif_dl_en.Raw = CAMCTL4_TIF_DL_EN_VALUE;
				hsf_camctl5_tif_dl_en.Raw = CAMCTL5_TIF_DL_EN_VALUE;
				/*
				 * raw_sel secure lock is enabled & set to "only accept data from rawi_r2".
				 * since no data comes from rawi_r2, this can prevent hacker trying to open
				 * vf before seninf is ready. (vf will not be protected by DAPC on 6993)
				 *
				 * The correct raw_sel secure lock will be set in function camsys_stream_on().
				 */
				hsf_raw_sel_lock.Raw = 0x21;
			} else {
				//clear all the setting if hsf disabled
				hsf_camctl_cid.Raw =   0; hsf_camctl3_cid.Raw =  0; hsf_camctl2_cid.Raw =  0;
				hsf_camctl4_cid.Raw =  0;
				hsf_camctl_prot.Raw =  0; hsf_camctl2_prot.Raw = 0; hsf_camctl4_prot.Raw = 0;
				hsf_raw_sec_ctrl.Raw = 0; hsf_yuv_sec_ctrl.Raw = 0; hsf_cq_sec_ctrl.Raw =  0;
				hsf_sec_0.Raw =        0; hsf_sec_1.Raw =        0; hsf_yuv_sec_0.Raw =    0;
				hsf_dom_1.Raw =        0; hsf_dom_2.Raw =        0; hsf_dom_10.Raw =       0;
				hsf_dom_13.Raw =       0;
				hsf_yuv_dom_0.Raw =    0; hsf_yuv_dom_1.Raw =    0; hsf_yuv_dom_2.Raw =    0;
				hsf_yuv_dom_3.Raw =    0; hsf_yuv_dom_4.Raw =    0;
				hsf_raw_sel_lock.Raw = 0;
			}
			//DL_EN
			ret |= camsys_sec_writeio(SECIO_CAM_CTL, CAMCTL_TIF_DL_EN, 0x0);
			ret |= camsys_sec_writeio(SECIO_CAM_CTL, CAMCTL_OTR_DL_EN, 0x0);
			ret |= camsys_sec_writeio(SECIO_CAM_CTL2, CAMCTL2_TIF_DL_EN, 0x0);
			ret |= camsys_sec_writeio(SECIO_CAM_CTL3, CAMCTL4_TIF_DL_EN, 0x0);
			ret |= camsys_sec_writeio(SECIO_CAM_CTL4, CAMCTL5_TIF_DL_EN, 0x0);
			//CAMCTL_ROOT_CID
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMCTL_ROOT_CID, hsf_camctl_cid.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT3, CAMCTL3_ROOT_CID, hsf_camctl3_cid.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMCTL2_ROOT_CID, hsf_camctl2_cid.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT4, CAMCTL4_ROOT_CID, hsf_camctl4_cid.Raw);
			//set statistic dma protetion
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMCTL_ROOT_STAT_PROT_EN, hsf_camctl_prot.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMCTL2_ROOT_STAT_PROT_EN, hsf_camctl2_prot.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT4, CAMCTL4_ROOT_STAT_PROT_EN, hsf_camctl4_prot.Raw);
			//set dma secure ctrl (local sid)
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMRAWDMA_ROOT_SECURE_CTRL, hsf_raw_sec_ctrl.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMYUVDMA_ROOT_SECURE_CTRL, hsf_yuv_sec_ctrl.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT1, CQDMA_ROOT_SECURE_CTRL, hsf_cq_sec_ctrl.Raw);
			//set gsecure value
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMRAWDMA_ROOT_SECURE_REGISTER_0, hsf_sec_0.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMRAWDMA_ROOT_SECURE_REGISTER_1, hsf_sec_1.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMYUVDMA_ROOT_SECURE_REGISTER_0, hsf_yuv_sec_0.Raw);
			//set raw gdomain value
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_1, hsf_dom_1.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_2, hsf_dom_2.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_10, hsf_dom_10.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMRAWDMA_ROOT_DOMAIN_REGISTER_13, hsf_dom_13.Raw);
			//set yuv gdomain value
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_0, hsf_yuv_dom_0.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_1, hsf_yuv_dom_1.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_2, hsf_yuv_dom_2.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_3, hsf_yuv_dom_3.Raw);
			ret |= camsys_sec_writeio(SECIO_ROOT2, CAMYUVDMA_ROOT_DOMAIN_REGISTER_4, hsf_yuv_dom_4.Raw);
			//set raw_sel secure lock
			ret |= camsys_sec_writeio(SECIO_ROOT1, CAMCTL_ROOT_RAW_SEL_SECURE_LOCK, hsf_raw_sel_lock.Raw);
			if (bSecure) {
				//reopen dl_en after cid setting
				ret |= camsys_sec_writeio(SECIO_CAM_CTL, CAMCTL_TIF_DL_EN, hsf_camctl_tif_dl_en.Raw);
				ret |= camsys_sec_writeio(SECIO_CAM_CTL, CAMCTL_OTR_DL_EN, hsf_camctl_otr_dl_en.Raw);
				ret |= camsys_sec_writeio(SECIO_CAM_CTL2, CAMCTL2_TIF_DL_EN, hsf_camctl2_tif_dl_en.Raw);
				ret |= camsys_sec_writeio(SECIO_CAM_CTL3, CAMCTL4_TIF_DL_EN, hsf_camctl4_tif_dl_en.Raw);
				ret |= camsys_sec_writeio(SECIO_CAM_CTL4, CAMCTL5_TIF_DL_EN, hsf_camctl5_tif_dl_en.Raw);
			}
			register_dump(i + 1, 0);
		}
	}
	if(ret)
		CAMSYS_SEC_LOG("secure register config  Fail!");
	else
		CAMSYS_SEC_LOG("secure register config  Success!");

	return ret;
}

int isp_sec_configCamsv_platform(uint64_t bSecure, uint64_t CamSVModule)
{
#undef FUNC
#define FUNC "[isp_sec_configCamsv_platform] "

	uint32_t SECIO_CAMSV = SECIO_ISP_CAMSV_A;
	int ret = 0;

	CAMSYS_SEC_LOG("+ Secure/CamSVModule:", bSecure, CamSVModule);

	int i, j;

	for (i = 0; i < SEC_CAM_MAX; i++) {
		if (CamSVModule & ((uint64_t)1 << i)) {
			switch (i) {
			case SEC_CAM_A:
				SECIO_CAMSV = SECIO_ISP_CAMSV_A;
				break;
			case SEC_CAM_B:
				SECIO_CAMSV = SECIO_ISP_CAMSV_B;
				break;
			case SEC_CAM_C:
				SECIO_CAMSV = SECIO_ISP_CAMSV_C;
				break;
			default:
				CAMSYS_SEC_LOG("Camsv Module invalid! CamSVModule:", CamSVModule);
				return -1;
			}
			if (bSecure) {
				// CID 14 [3:0]
				ret |= camsys_sec_writeio(SECIO_CAMSV, CAMSVCENTRAL_ROOT_CAMSV_CID, CAMSV_ROOT_CID_VALUE);
				ret |= camsys_sec_writeio(SECIO_CAMSV,
						CAMSVCENTRAL_ROOT_RAWA_CID + i * 4, CAMSV_ROOT_CID_VALUE);
				for (j = CAMSV_TAG_IMG_START; j < CAMSV_TAG_IMG_END; j++) {
					// ROOT_SECURE_REG = gsecure[31]; gdomain[7:0]
					// gdomain = AID 7 [3:0]; SID 9 [7:4]
					// img
					ret |= camsys_sec_writeio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x0 + (j * 4), CAMSV_DMA_VALUE);
					// len
					ret |= camsys_sec_writeio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x40 + (j * 4), CAMSV_DMA_VALUE);
				}
			} else {
				// CID 14 [3:0]
				ret |= camsys_sec_writeio(SECIO_CAMSV, CAMSVCENTRAL_ROOT_CAMSV_CID, 0x0);
				for (j = CAMSV_TAG_IMG_START; j < CAMSV_TAG_IMG_END; j++) {
					// ROOT_SECURE_REG = gsecure[31]; gdomain[7:0]
					// gdomain = AID 7 [3:0]; SID 9 [7:4]
					// img
					ret |= camsys_sec_writeio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x0 + (j * 4), 0x0);
					// len
					ret |= camsys_sec_writeio(SECIO_CAMSV, CAMSV_DMA_SHIFT + 0x40 + (j * 4), 0x0);
				}
			}
			register_dump(0, i + 1);
		}
	}
	if(ret)
		CAMSYS_SEC_LOG("camsv secure register config  Fail!");
	else
		CAMSYS_SEC_LOG("camsv secure register config  Success!");

	return ret;
}
