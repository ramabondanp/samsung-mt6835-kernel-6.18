// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/types.h>
#include <pkvm_sys.h>
#include <seninf_ta.h>

#include "pkvm_seninf_hyp.h"
#include "seninf_auth.h"
#include "seninf_drv_csi_info.h"
#include "seninf_tee_reg.h"
#include "seninf_util.h"
#include "sensor_cfg_sec.h"

#undef PFX
#define PFX "[sensor_auth]"

#define camsys_check_value 0x43
#define sensor_check_value 0x53

#if SENINF_CID_EN
#define CID_VALUE 14
#define CID_VALUE_INIT 0
#define RDY_MASK_GROUP_ID 9
#define RDY_MASK_GROUP_ID_INIT 0
#endif

#ifdef SENINF_UT
#define SENINF_AUTH_CAMSV_MIN          SENINF_OUTMUX0
#define SENINF_AUTH_CAMSV_MAX          SENINF_OUTMUX_NUM
#define SENINF_AUTH_CAM_MIN            SENINF_OUTMUX0
#define SENINF_AUTH_CAM_MAX            SENINF_OUTMUX_NUM
#else
#define SENINF_AUTH_CAMSV_MIN          SENINF_OUTMUX0
#define SENINF_AUTH_CAMSV_MAX          SENINF_OUTMUX4
#define SENINF_AUTH_CAM_MIN            SENINF_OUTMUX5
#define SENINF_AUTH_CAM_MAX            SENINF_OUTMUX7
#endif

#define LOG_MORE 1
#define DUMP_MORE 1

#define SENINF_MUX_VR_FIRST 0
#define SENINF_MUX_VR_LAST 54
#define SENINF_VC_SPLIT_NONE_FOR_PDP_NUM 4
#define PDP_MUX_LAST SENINF_MUX14
#define PDP_CAM_MUX_LAST SENINF_CAM_MUX43
#define SENINF_VC_SPLIT_NONE_FOR_UISP_NUM 1
#define UISP_MUX_START SENINF_MUX15
#define UISP_MUX_LAST SENINF_MUX15
#define UISP_CAM_MUX_FIRST SENINF_CAM_MUX44
#define UISP_CAM_MUX_LAST SENINF_CAM_MUX44

#define SAT_MUX_FACTOR 8
#define SV_NORMAL_MUX_FACTOR 1
#define RAW_MUX_FACTOR 4
#define PDP_MUX_FACTOR 1

#define SAT_MUX_VR_FIRST SENINF_CAM_MUX0
#define SAT_MUX_VR_LAST SENINF_CAM_MUX31
#define SAT_MUX_FIRST SENINF_MUX1
#define SAT_MUX_LAST SENINF_MUX4
#define SAT_CAM_MUX_FIRST SENINF_CAM_MUX0
#define SAT_CAM_MUX_LAST SENINF_CAM_MUX31

#define SV_NORMAL_MUX_VR_FIRST SENINF_CAM_MUX32
#define SV_NORMAL_MUX_VR_LAST SENINF_CAM_MUX33
#define SV_NORMAL_MUX_FIRST SENINF_MUX5
#define SV_NORMAL_MUX_LAST SENINF_MUX6
#define SV_NORMAL_CAM_MUX_FIRST SENINF_CAM_MUX32
#define SV_NORMAL_CAM_MUX_LAST SENINF_CAM_MUX33

#define RAW_MUX_VR_FIRST SENINF_CAM_MUX34
#define RAW_MUX_FIRST SENINF_MUX7
#define RAW_MUX_LAST SENINF_MUX10
#define RAW_CAM_MUX_FIRST SENINF_CAM_MUX34
#define RAW_CAM_MUX_LAST SENINF_CAM_MUX39

#define PDP_MUX_FIRST SENINF_MUX11
#define PDP_CAM_MUX_FIRST SENINF_CAM_MUX40

enum Seninf_async_enum g_seninf;
enum Seninf_outmux_enum g_seninf_outmux[SENINF_OUTMUX_NUM];
int g_seninf_lock_flag;
int g_multi_sensor_individual_flag;
int g_multi_sensor_current_port = -1;
uint32_t g_count;

#undef DAPC_EN
#ifndef DAPC_EN
struct Seninf_tee_reg *g_preg_va;
#endif

#define P1_CCU_READY 1
#define SMPU_NO_VIOLATION 1

void *get_chk_va(void);

#ifdef HW_PORT_NOT_RDY
#else
int ApiISPGetSecureState(uint64_t pa, struct SecMgr_CamInfo *sensor_check, int ret)
{
#undef FUNC
#define FUNC "[ApiISPGetSecureState]"

	SENINF_SEC_LOG("++");

#if SMPU_NO_VIOLATION
	void *chk_va = get_chk_va();

	sensor_check = (struct SecMgr_CamInfo *)chk_va;
	SENINF_SEC_LOG("P1 secure status/tg value:",
		sensor_check->Sec_status, sensor_check->SecTG);
#if P1_CCU_READY
	if (sensor_check->Sec_status == camsys_check_value && ret == SENINF_RETURN_SUCCESS) {
		sensor_check->Sec_status = sensor_check_value;
		g_seninf_lock_flag = 1;
		SENINF_SEC_LOG("sensor return value,Sec_status/lock_flag:",
			sensor_check->Sec_status,
			(unsigned long long)g_seninf_lock_flag);
	} else {
		sensor_check->Sec_status = SENINF_AUTH_FAILED;
		if (ret < 0) {
			if (g_seninf_lock_flag < 0) {
				SENINF_SEC_LOG("secure status have error,ret < 0/lock_flag < 0:",
					(unsigned long long)(unsigned int)ret,
					(unsigned long long)(unsigned int)g_seninf_lock_flag);
			} else {
				SENINF_SEC_LOG("secure status have error,ret < 0/lock_flag:",
					(unsigned long long)(unsigned int)ret,
					(unsigned long long)g_seninf_lock_flag);
			}
		} else {
			if (g_seninf_lock_flag < 0) {
				SENINF_SEC_LOG("secure status not camsys chk value,ret/lock_flag < 0:",
					(unsigned long long)ret,
					(unsigned long long)(unsigned int)g_seninf_lock_flag);
			} else {
				SENINF_SEC_LOG("secure status not camsys chk value,ret/lock_flag:",
					(unsigned long long)ret,
					(unsigned long long)g_seninf_lock_flag);
			}
		}
	}
#else
	sensor_check->Sec_status = sensor_check_value;
	g_seninf_lock_flag = 1;
	SENINF_SEC_LOG("sensor return value,Sec_status/lock_flag:",
		sensor_check->Sec_status, g_seninf_lock_flag);
#endif
#else
	SENINF_SEC_LOG("bypass smpu violation");
	if (ret == SENINF_RETURN_SUCCESS) {
		g_seninf_lock_flag = 1;
		SENINF_SEC_LOG("sensor return value bypass,lock_flag:", g_seninf_lock_flag);
	} else {
		CALL_FROM_OPS("secure status have error,ret/lock_flag:",
			ret, g_seninf_lock_flag);
	}
#endif
	SENINF_SEC_LOG("--");

	return 0;
}
#endif

#ifdef HW_PORT_NOT_RDY
#else
int seninf_auth_is_outmux_en(struct Seninf_tee_reg *preg, enum Seninf_outmux_enum outmux)
{
#undef FUNC
#define FUNC "[seninf_auth_is_outmux_en]"

	SENINF_SEC_LOG("++");

	int ret = 0;
	uint32_t seninf_outmux_tag_en = 0;
	uint32_t seninf_outmux_tag_vcdt_read = 0;

	if (outmux >= SENINF_OUTMUX_NUM)
		return SENINF_OUTMUX_ERROR;

	switch (outmux) {
	case SENINF_OUTMUX0:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_3],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_3],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_4],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_4],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_5],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_5],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_6],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_6],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_7],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_7],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	case SENINF_OUTMUX1:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_3],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_3],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_4],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_4],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_5],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_5],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_6],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_6],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_7],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_7],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	case SENINF_OUTMUX2:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_3],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_3],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_4],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_4],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_5],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_5],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_6],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_6],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_7],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_7],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	case SENINF_OUTMUX3:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_3],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_3],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_4],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_4],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_5],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_5],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_6],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_6],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_7],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_7],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	case SENINF_OUTMUX4:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_3],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_3],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_4],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_4],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_5],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_5],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_6],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_6],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_7],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_7],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	case SENINF_OUTMUX5:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	case SENINF_OUTMUX6:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	case SENINF_OUTMUX7:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_0],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_1],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_1],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_2],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_2],
			&seninf_outmux_tag_vcdt_read);
		seninf_outmux_tag_en |= seninf_outmux_tag_vcdt_read & 0x1;
		break;
	default:
		SENINF_SEC_LOG("invalid");
		break;
	}

	if (ret < 0) {
		SENINF_SEC_LOG("-- SENINF_OUTMUX/TAG_EN/ret value < 0:",
			outmux, seninf_outmux_tag_en, (unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("-- SENINF_OUTMUX/TAG_EN/ret:",
			outmux, seninf_outmux_tag_en, (unsigned long long)ret);
	}

	return seninf_outmux_tag_en;
}
#endif

#ifdef HW_PORT_NOT_RDY
#else
enum Seninf_async_enum seninf_auth_get_async(struct Seninf_tee_reg *preg, enum Seninf_outmux_enum outmux)
{
#undef FUNC
#define FUNC "[seninf_auth_get_async]"

	SENINF_SEC_LOG("++");

	struct Seninf_tee_reg_outmux *preg_outmux = preg->seninf_outmux;

	if (outmux >= SENINF_OUTMUX_NUM)
		return SENINF_ASYNC_ENUM_ERROR;

	preg_outmux += outmux;

	SENINF_SEC_LOG("-- outmux/outmux_src:",
		outmux, ((preg_outmux->SENINF_TEE_OUTMUX_SRC_SEL) >> 4) & 0x7);

	return (enum Seninf_async_enum)(((preg_outmux->SENINF_TEE_OUTMUX_SRC_SEL) >> 4) & 0x7);
}
#endif

#ifdef HW_PORT_NOT_RDY
#else
#if SENINF_CID_EN
int seninf_CID_handler(enum Seninf_async_enum seninf, enum Seninf_outmux_enum outmux, int enable)
{
#undef FUNC
#define FUNC "[seninf_CID_handler]"

	/* Ensure safe integer conversion to unsigned long long */
	if (enable < 0) {
		SENINF_SEC_LOG("++ enable < 0:",
			(unsigned long long)(unsigned int)enable);
	} else {
		SENINF_SEC_LOG("++ enable:",
			(unsigned long long)enable);
	}

	int ret = SENINF_RETURN_SUCCESS;
	uint32_t cid_value = CID_VALUE;

	uint32_t seninf_outmux_csr_cfg_ctrl_value = 0;
	uint32_t seninf_outmux_csr_cfg_ctrl_value_read = 0;
	uint32_t root_sensor_cid_value = CID_VALUE_INIT;
	uint32_t root_sensor_cid_value_read = CID_VALUE_INIT;
	uint32_t root_tsrec_cid_value = CID_VALUE_INIT;
	uint32_t root_tsrec_cid_value_read = CID_VALUE_INIT;
	uint32_t root_outmux_cid_value = CID_VALUE_INIT;
	uint32_t root_outmux_cid_value_read = CID_VALUE_INIT;

	uint32_t root_rdy_mask_group_id = RDY_MASK_GROUP_ID;
	uint32_t root_rdy_mask_group_id_value = RDY_MASK_GROUP_ID_INIT;
	uint32_t root_rdy_mask_group_id_value_read = RDY_MASK_GROUP_ID_INIT;
	uint32_t root_rdy_mask_cid_value = CID_VALUE_INIT;
	uint32_t root_rdy_mask_cid_value_read = CID_VALUE_INIT;

	if (enable < 0) {
		ret = SENINF_RETURN_ERROR;
		if (ret < 0) {
			SENINF_SEC_LOG("invalid parameter,enable/ret < 0:",
				(unsigned long long)(unsigned int)enable,
				(unsigned long long)(unsigned int)ret);
		}

		return ret;
	}

	if (seninf >= SENINF_ASYNC_NUM)
		return SENINF_RETURN_ERROR;

	if (outmux >= SENINF_OUTMUX_NUM)
		return SENINF_RETURN_ERROR;

	// 1st step: check DL_EN
	if (enable) {
		switch (outmux) {
		case SENINF_OUTMUX0:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX0_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX0_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX0_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX0_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX1:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX1_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX1_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX1_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX1_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX2:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX2_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX2_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX2_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX2_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX3:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX3_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX3_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX3_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX3_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX4:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX4_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX4_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX4_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX4_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX5:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX5_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX5_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX5_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX5_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX6:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX6_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX6_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX6_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX6_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX7:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX7_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX7_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("Error:outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read & (~0x1000U);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX7_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX7_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		default:
			SENINF_SEC_LOG("invalid,outmux:", outmux);
			break;
		}
		if (ret < 0) {
			SENINF_SEC_LOG("-- outmux/seninf_outmux_csr_cfg_ctrl_value_read:",
				outmux, seninf_outmux_csr_cfg_ctrl_value_read);
			SENINF_SEC_LOG("-- seninf_outmux_csr_cfg_ctrl_value_write/ret < 0:",
				seninf_outmux_csr_cfg_ctrl_value,
				(unsigned long long)(unsigned int)ret);
		} else {
			SENINF_SEC_LOG("-- outmux/seninf_outmux_csr_cfg_ctrl_value_read/_write/ret:",
				outmux, seninf_outmux_csr_cfg_ctrl_value_read,
				seninf_outmux_csr_cfg_ctrl_value,
				(unsigned long long)ret);
		}
	}

	// 2nd step: write cid value to sensor/tsrec cid
	root_sensor_cid_value = cid_value;
	root_tsrec_cid_value = cid_value;
	switch (seninf) {
	case SENINF_ASYNC_0:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_0_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_0_0], &root_sensor_cid_value_read);
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_0],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_0], &root_tsrec_cid_value_read);
		if (enable) {
			root_sensor_cid_value |= root_sensor_cid_value_read;
			root_tsrec_cid_value |= root_tsrec_cid_value_read;
		} else {
			root_sensor_cid_value = root_sensor_cid_value_read & ~root_sensor_cid_value;
			root_tsrec_cid_value = root_tsrec_cid_value_read & ~root_tsrec_cid_value;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_0_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_0_0], root_sensor_cid_value);
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_0],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_0], root_tsrec_cid_value);
		break;
	case SENINF_ASYNC_1:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_1_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_1_0], &root_sensor_cid_value_read);
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_2],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_2], &root_tsrec_cid_value_read);
		if (enable) {
			root_sensor_cid_value |= root_sensor_cid_value_read;
			root_tsrec_cid_value |= root_tsrec_cid_value_read;
		} else {
			root_sensor_cid_value = root_sensor_cid_value_read & ~root_sensor_cid_value;
			root_tsrec_cid_value = root_tsrec_cid_value_read & ~root_tsrec_cid_value;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_1_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_1_0], root_sensor_cid_value);
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_2],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_2], root_tsrec_cid_value);
		break;
	case SENINF_ASYNC_2:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_2_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_2_0], &root_sensor_cid_value_read);
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_4],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_4], &root_tsrec_cid_value_read);
		if (enable) {
			root_sensor_cid_value |= root_sensor_cid_value_read;
			root_tsrec_cid_value |= root_tsrec_cid_value_read;
		} else {
			root_sensor_cid_value = root_sensor_cid_value_read & ~root_sensor_cid_value;
			root_tsrec_cid_value = root_tsrec_cid_value_read & ~root_tsrec_cid_value;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_2_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_2_0], root_sensor_cid_value);
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_4],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_4], root_tsrec_cid_value);
		break;
	case SENINF_ASYNC_3:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_3_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_3_0], &root_sensor_cid_value_read);
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_6],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_6], &root_tsrec_cid_value_read);
		if (enable) {
			root_sensor_cid_value |= root_sensor_cid_value_read;
			root_tsrec_cid_value |= root_tsrec_cid_value_read;
		} else {
			root_sensor_cid_value = root_sensor_cid_value_read & ~root_sensor_cid_value;
			root_tsrec_cid_value = root_tsrec_cid_value_read & ~root_tsrec_cid_value;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_3_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_3_0], root_sensor_cid_value);
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_6],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_6], root_tsrec_cid_value);
		break;
	case SENINF_ASYNC_4:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_4_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_4_0], &root_sensor_cid_value_read);
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_8],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_8], &root_tsrec_cid_value_read);
		if (enable) {
			root_sensor_cid_value |= root_sensor_cid_value_read;
			root_tsrec_cid_value |= root_tsrec_cid_value_read;
		} else {
			root_sensor_cid_value = root_sensor_cid_value_read & ~root_sensor_cid_value;
			root_tsrec_cid_value = root_tsrec_cid_value_read & ~root_tsrec_cid_value;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_4_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_4_0], root_sensor_cid_value);
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_8],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_8], root_tsrec_cid_value);
		break;
	case SENINF_ASYNC_5:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_5_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_5_0], &root_sensor_cid_value_read);
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_10],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_10], &root_tsrec_cid_value_read);
		if (enable) {
			root_sensor_cid_value |= root_sensor_cid_value_read;
			root_tsrec_cid_value |= root_tsrec_cid_value_read;
		} else {
			root_sensor_cid_value = root_sensor_cid_value_read & ~root_sensor_cid_value;
			root_tsrec_cid_value = root_tsrec_cid_value_read & ~root_tsrec_cid_value;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_5_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_5_0], root_sensor_cid_value);
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_TSREC_CID_10],
			gseninf_drv_reg_addr[SENINF_ROOT_TSREC_CID_10], root_tsrec_cid_value);
		break;
	default:
		SENINF_SEC_LOG("SENINF_CID invalid,seninf:", seninf);
		break;
	}

#if LOG_MORE
	if (ret < 0) {
		SENINF_SEC_LOG("2nd check,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("2nd check,ret:",
			(unsigned long long)ret);
	}
#endif

	// 3rd step: write cid value to outmux cid
	root_outmux_cid_value = cid_value;
	switch (outmux) {
	case SENINF_OUTMUX0:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_0],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_0], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_0],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_0], root_outmux_cid_value);
		break;
	case SENINF_OUTMUX1:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_1],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_1], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_1],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_1], root_outmux_cid_value);
		break;
	case SENINF_OUTMUX2:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_2],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_2], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_2],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_2], root_outmux_cid_value);
		break;
	case SENINF_OUTMUX3:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_3],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_3], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_3],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_3], root_outmux_cid_value);
		break;
	case SENINF_OUTMUX4:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_4],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_4], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_4],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_4], root_outmux_cid_value);
		break;
	case SENINF_OUTMUX5:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_5],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_5], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_5],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_5], root_outmux_cid_value);
		break;
	case SENINF_OUTMUX6:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_6],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_6], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_6],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_6], root_outmux_cid_value);
		break;
	case SENINF_OUTMUX7:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_7],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_7], &root_outmux_cid_value_read);
		if (enable)
			root_outmux_cid_value |= root_outmux_cid_value_read;
		else
			root_outmux_cid_value = root_outmux_cid_value_read & ~root_outmux_cid_value;
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_7],
			gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_7], root_outmux_cid_value);
		break;
	default:
		SENINF_SEC_LOG("SENINF_CID invalid,outmux:", outmux);
		break;
	}

#if LOG_MORE
	if (ret < 0) {
		SENINF_SEC_LOG("3rd check,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("3rd check,ret:",
			(unsigned long long)ret);
	}
#endif

	// 4th step: check outmux rdy grp sel, then write grp id to it
	switch (outmux) {
	case SENINF_OUTMUX0:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX0_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX0_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				ret = SENINF_RETURN_ERROR;
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX0_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX0_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	case SENINF_OUTMUX1:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX1_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX1_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				ret = SENINF_RETURN_ERROR;
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX1_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX1_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	case SENINF_OUTMUX2:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX2_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX2_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				ret = SENINF_RETURN_ERROR;
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX2_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX2_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	case SENINF_OUTMUX3:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX3_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX3_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				ret = SENINF_RETURN_ERROR;
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX3_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX3_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	case SENINF_OUTMUX4:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX4_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX4_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				ret = SENINF_RETURN_ERROR;
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX4_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX4_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	case SENINF_OUTMUX5:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX5_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX5_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				ret = SENINF_RETURN_ERROR;
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX5_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX5_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	case SENINF_OUTMUX6:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX6_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX6_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				ret = SENINF_RETURN_ERROR;
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX6_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX6_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	case SENINF_OUTMUX7:
		ret |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_OUTMUX7_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX7_CAM_RDY_GRP_SEL],
			&root_rdy_mask_group_id_value_read);
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("check,ret < 0/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)(unsigned int)ret, outmux, root_rdy_mask_group_id_value_read);
		} else {
			SENINF_SEC_LOG("check,ret/outmux/root_rdy_mask_group_id_value_read:",
				(unsigned long long)ret, outmux, root_rdy_mask_group_id_value_read);
		}
	#endif
		if (enable) {
			root_rdy_mask_group_id_value = root_rdy_mask_group_id;
		} else {
			if (root_rdy_mask_group_id_value_read != root_rdy_mask_group_id) {
				SENINF_SEC_LOG("[Error] outmux/root_rdy_mask_group_id:",
					outmux, root_rdy_mask_group_id);
				SENINF_SEC_LOG("[Error] root_rdy_mask_group_id_value_read:",
					root_rdy_mask_group_id_value_read);
				return ret;
			}
			root_rdy_mask_group_id_value = 0;
		}
		ret |= SECIO_WRITE(
			gseninf_drv_reg_base[SENINF_OUTMUX7_CAM_RDY_GRP_SEL],
			gseninf_drv_reg_addr[SENINF_OUTMUX7_CAM_RDY_GRP_SEL],
			root_rdy_mask_group_id_value);
		break;
	default:
		SENINF_SEC_LOG("SENINF_CID invalid,outmux:", outmux);
		break;
	}

	root_rdy_mask_cid_value = cid_value;

#if LOG_MORE
	if (ret < 0) {
		SENINF_SEC_LOG("4th check,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("4th check,ret:",
			(unsigned long long)ret);
	}
#endif

	/* config group 9 */
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_9],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_9], &root_rdy_mask_cid_value_read);
	if (enable)
		root_rdy_mask_cid_value |= root_rdy_mask_cid_value_read;
	else
		root_rdy_mask_cid_value = root_rdy_mask_cid_value_read & ~root_rdy_mask_cid_value;
	ret |= SECIO_WRITE(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_9],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_9], root_rdy_mask_cid_value);

	if (enable) {
		switch (outmux) {
		case SENINF_OUTMUX0:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX0_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX0_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX0_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX0_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX1:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX1_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX1_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX1_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX1_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX2:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX2_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX2_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX2_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX2_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX3:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX3_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX3_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX3_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX3_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX4:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX4_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX4_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX4_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX4_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX5:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX5_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX5_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX5_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX5_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX6:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX6_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX6_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX6_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX6_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		case SENINF_OUTMUX7:
			ret |= SECIO_READ(
				gseninf_drv_reg_base[SENINF_OUTMUX7_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX7_CSR_CFG_CTRL],
				&seninf_outmux_csr_cfg_ctrl_value_read);
			if (ret < 0) {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret < 0:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)(unsigned int)ret);
			} else {
				SENINF_SEC_LOG("++ outmux/seninf_outmux_csr_cfg_ctrl_value_read/ret:",
					outmux, seninf_outmux_csr_cfg_ctrl_value_read,
					(unsigned long long)ret);
			}

			seninf_outmux_csr_cfg_ctrl_value = seninf_outmux_csr_cfg_ctrl_value_read | (0x1 << 12);

			ret |= SECIO_WRITE(
				gseninf_drv_reg_base[SENINF_OUTMUX7_CSR_CFG_CTRL],
				gseninf_drv_reg_addr[SENINF_OUTMUX7_CSR_CFG_CTRL],
				seninf_outmux_csr_cfg_ctrl_value);
			break;
		default:
			SENINF_SEC_LOG("invalid,outmux:", outmux);
			break;
		}
		if (ret < 0) {
			SENINF_SEC_LOG("-- outmux/seninf_outmux_csr_cfg_ctrl_value_read:",
				outmux, seninf_outmux_csr_cfg_ctrl_value_read);
			SENINF_SEC_LOG("-- seninf_outmux_csr_cfg_ctrl_value_write/ret < 0:",
				seninf_outmux_csr_cfg_ctrl_value,
				(unsigned long long)(unsigned int)ret);
		} else {
			SENINF_SEC_LOG("-- outmux/seninf_outmux_csr_cfg_ctrl_value_read/_write/ret:",
				outmux, seninf_outmux_csr_cfg_ctrl_value_read,
				seninf_outmux_csr_cfg_ctrl_value, (unsigned long long)ret);
		}
	}

#if LOG_MORE
	if (ret < 0) {
		SENINF_SEC_LOG("config group 9 check,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("config group 9 check,ret:",
			(unsigned long long)ret);
	}

	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_0_0],
		gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_0_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_0_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_0_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_1_0],
		gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_1_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_1_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_1_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_2_0],
		gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_2_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_2_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_2_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_3_0],
		gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_3_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_3_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_3_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_4_0],
		gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_4_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_4_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_4_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_SENSOR_CID_5_0],
		gseninf_drv_reg_addr[SENINF_ROOT_SENSOR_CID_5_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_5_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_SENSOR_CID_5_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}

	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_0],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_1],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_1], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_1 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_1 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_2],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_2], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_2 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_2 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_3],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_3], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_3 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_3 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_4],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_4], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_4 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_4 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_5],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_5], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_5 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_5 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_6],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_6], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_6 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_6 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_OUTMUX_CID_7],
		gseninf_drv_reg_addr[SENINF_ROOT_OUTMUX_CID_7], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_7 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_OUTMUX_CID_7 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}

	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_0],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_0], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_0 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_0 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_1],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_1], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_1 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_1 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_2],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_2], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_2 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_2 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_3],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_3], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_3 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_3 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_4],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_4], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_4 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_4 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_5],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_5], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_5 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_5 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_6],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_6], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_6 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_6 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_7],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_7], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_7 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_7 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_8],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_8], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_8 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_8 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
	cid_value = 0;
	ret |= SECIO_READ(
		gseninf_drv_reg_base[SENINF_ROOT_RDY_MASK_CID_9],
		gseninf_drv_reg_addr[SENINF_ROOT_RDY_MASK_CID_9], &cid_value);
	if (ret < 0) {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_9 read done,ret < 0/cid_value:",
			(unsigned long long)(unsigned int)ret, cid_value);
	} else {
		SENINF_SEC_LOG("SENINF_ROOT_RDY_MASK_CID_9 read done,ret/cid_value:",
			(unsigned long long)ret, cid_value);
	}
#endif

	return ret;
}
#else
#endif /* SENINF_CID_EN */
#endif

#ifdef HW_PORT_NOT_RDY
#else
int seninf_lock_exclude_enable(struct Seninf_tee_reg *preg,
	enum Seninf_async_enum seninf, enum Seninf_outmux_enum outmux)
{
#undef FUNC
#define FUNC "[seninf_lock_exclude_enable]"

	int ret = SENINF_RETURN_SUCCESS;

	SENINF_SEC_LOG("++");

	if (g_preg_va == NULL) {
		ret = SENINF_RETURN_ERROR_MAPPING_FAIL;
		if (ret < 0) {
			SENINF_SEC_LOG("invalid address,ret < 0:",
				(unsigned long long)(unsigned int)ret);
		}

		return ret;
	}

	if (seninf >= SENINF_ASYNC_NUM)
		return SENINF_RETURN_ERROR;

	if (outmux >= SENINF_OUTMUX_NUM)
		return SENINF_RETURN_ERROR;

	g_seninf = seninf;
	g_seninf_outmux[g_count] = outmux;
#if SENINF_CID_EN
	ret |= seninf_CID_handler(seninf, outmux, 1);
	if (ret < 0) {
		SENINF_SEC_LOG("-- seninf_CID_handler done,ret < 0:",
			(unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("-- seninf_CID_handler done,ret:",
			(unsigned long long)ret);
	}
#else
	SENINF_SEC_LOG("-- not defined SENINF_CID_EN");
#endif /* SENINF_CID_EN */
	return ret;
}
#endif

#ifdef HW_PORT_NOT_RDY
#else
int seninf_lock_exclude_disable(void)
{
#undef FUNC
#define FUNC "[seninf_lock_exclude_disable]"

	int ret = SENINF_RETURN_SUCCESS;

	SENINF_SEC_LOG("++");

	if (g_preg_va == NULL) {
		ret = SENINF_RETURN_ERROR_MAPPING_FAIL;
		if (ret < 0) {
			SENINF_SEC_LOG("invalid address,ret < 0:",
				(unsigned long long)(unsigned int)ret);
		}

		return ret;
	}

	if (g_count > 0) {
		while (g_count) {
			SENINF_SEC_LOG("disable start,g_count/outmux:",
				g_count, g_seninf_outmux[g_count]);
			ret |= seninf_CID_handler(g_seninf, g_seninf_outmux[g_count], 0);
			g_seninf_outmux[g_count] = SENINF_OUTMUX_ERROR;
			g_count--;
		}
		SENINF_SEC_LOG("disable done,g_count:", g_count);
	}

	g_preg_va = 0;
	g_seninf = SENINF_ASYNC_ENUM_ERROR;
	g_seninf_lock_flag = 0;
	g_multi_sensor_individual_flag = 0;
	g_multi_sensor_current_port = -1;
	g_multi_secure_csi_port_front = CUSTOM_CFG_CSI_PORT_NONE;
	g_multi_secure_csi_port_rear = CUSTOM_CFG_CSI_PORT_NONE;

	if (g_multi_sensor_current_port < 0) {
		SENINF_SEC_LOG("-- ind_flag/cur_port < 0:",
			g_multi_sensor_individual_flag,
			(unsigned long long)(unsigned int)g_multi_sensor_current_port);
	} else {
		SENINF_SEC_LOG("-- ind_flag/cur_port:",
			g_multi_sensor_individual_flag,
			(unsigned long long)g_multi_sensor_current_port);
	}

	SENINF_SEC_LOG("-- front/rear:",
		g_multi_secure_csi_port_front, g_multi_secure_csi_port_rear);

	return ret;
}
#endif

#ifdef HW_PORT_NOT_RDY
#else
#define CMASV_TAG_MIN 0
#define CMASV_TAG_MAX 7
#define CMA_TAG_MIN 0
#define CMA_TAG_MAX 2
SENINF_RETURN seninf_check_outmux_dt(enum Seninf_outmux_enum outmux)
{
#undef FUNC
#define FUNC "[seninf_check_outmux_dt]"

	SENINF_SEC_LOG("++");

	SENINF_RETURN ret = SENINF_RETURN_ERROR;
	int ret_err = SENINF_RETURN_SUCCESS;
	uint32_t outmux_tag_vcdt_value = 0;
	uint32_t outmux_tag_en = 0;
	uint32_t outmux_tag_dt_value = 0;
	int tag = 0;

	switch (outmux) {
	case SENINF_OUTMUX0:
		for (tag = CMASV_TAG_MIN; tag <= CMASV_TAG_MAX; tag++) {
			switch(tag) {
			case 0:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_0],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_0],
					&outmux_tag_vcdt_value);
				break;
			case 1:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_1],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_1],
					&outmux_tag_vcdt_value);
				break;
			case 2:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_2],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_0_TAG_VCDT_FILT_2],
					&outmux_tag_vcdt_value);
				break;
			}

			if (ret_err != SENINF_RETURN_SUCCESS) {
				SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
				return SENINF_RETURN_ERROR;
			}

			outmux_tag_en = outmux_tag_vcdt_value & 0x1;
			outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
			if (outmux_tag_en &&
				((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
				ret = SENINF_RETURN_SUCCESS;
				SENINF_SEC_LOG("-- checked,ret/outmux/tag/outmux_tag_vcdt_value:",
					ret, outmux, tag, outmux_tag_vcdt_value);
				SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
					outmux_tag_en, outmux_tag_dt_value);
				break;
			}
		#if LOG_MORE
			if (ret < 0) {
				SENINF_SEC_LOG("-- checked none,ret < 0/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)(unsigned int)ret, outmux, tag, outmux_tag_vcdt_value);
			} else {
				SENINF_SEC_LOG("-- checked none,ret/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)ret, outmux, tag, outmux_tag_vcdt_value);
			}
			SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
		#endif
		}
		break;
	case SENINF_OUTMUX1:
		for (tag = CMASV_TAG_MIN; tag <= CMASV_TAG_MAX; tag++) {
			switch(tag) {
			case 0:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_0],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_0],
					&outmux_tag_vcdt_value);
				break;
			case 1:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_1],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_1],
					&outmux_tag_vcdt_value);
				break;
			case 2:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_2],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_1_TAG_VCDT_FILT_2],
					&outmux_tag_vcdt_value);
				break;
			}

			if (ret_err != SENINF_RETURN_SUCCESS) {
				SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
				return SENINF_RETURN_ERROR;
			}

			outmux_tag_en = outmux_tag_vcdt_value & 0x1;
			outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
			if (outmux_tag_en &&
				((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
				ret = SENINF_RETURN_SUCCESS;
				SENINF_SEC_LOG("-- checked,ret/outmux/tag/outmux_tag_vcdt_value:",
					ret, outmux, tag, outmux_tag_vcdt_value);
				SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
					outmux_tag_en, outmux_tag_dt_value);
				break;
			}
		#if LOG_MORE
			if (ret < 0) {
				SENINF_SEC_LOG("-- checked none,ret < 0/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)(unsigned int)ret, outmux, tag, outmux_tag_vcdt_value);
			} else {
				SENINF_SEC_LOG("-- checked none,ret/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)ret, outmux, tag, outmux_tag_vcdt_value);
			}
			SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
		#endif
		}
		break;
	case SENINF_OUTMUX2:
		for (tag = CMASV_TAG_MIN; tag <= CMASV_TAG_MAX; tag++) {
			switch(tag) {
			case 0:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_0],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_0],
					&outmux_tag_vcdt_value);
				break;
			case 1:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_1],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_1],
					&outmux_tag_vcdt_value);
				break;
			case 2:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_2],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_2_TAG_VCDT_FILT_2],
					&outmux_tag_vcdt_value);
				break;
			}

			if (ret_err != SENINF_RETURN_SUCCESS) {
				SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
				return SENINF_RETURN_ERROR;
			}

			outmux_tag_en = outmux_tag_vcdt_value & 0x1;
			outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
			if (outmux_tag_en &&
				((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
				ret = SENINF_RETURN_SUCCESS;
				SENINF_SEC_LOG("-- checked,ret/outmux/tag/outmux_tag_vcdt_value:",
					ret, outmux, tag, outmux_tag_vcdt_value);
				SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
					outmux_tag_en, outmux_tag_dt_value);
				break;
			}
		#if LOG_MORE
			if (ret < 0) {
				SENINF_SEC_LOG("-- checked none,ret < 0/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)(unsigned int)ret, outmux, tag, outmux_tag_vcdt_value);
			} else {
				SENINF_SEC_LOG("-- checked none,ret/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)ret, outmux, tag, outmux_tag_vcdt_value);
			}
			SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
		#endif
		}
		break;
	case SENINF_OUTMUX3:
		for (tag = CMASV_TAG_MIN; tag <= CMASV_TAG_MAX; tag++) {
			switch(tag) {
			case 0:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_0],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_0],
					&outmux_tag_vcdt_value);
				break;
			case 1:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_1],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_1],
					&outmux_tag_vcdt_value);
				break;
			case 2:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_2],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_3_TAG_VCDT_FILT_2],
					&outmux_tag_vcdt_value);
				break;
			}

			if (ret_err != SENINF_RETURN_SUCCESS) {
				SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
				return SENINF_RETURN_ERROR;
			}

			outmux_tag_en = outmux_tag_vcdt_value & 0x1;
			outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
			if (outmux_tag_en &&
				((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
				ret = SENINF_RETURN_SUCCESS;
				SENINF_SEC_LOG("-- checked,ret/outmux/tag/outmux_tag_vcdt_value:",
					ret, outmux, tag, outmux_tag_vcdt_value);
				SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
					outmux_tag_en, outmux_tag_dt_value);
				break;
			}
		#if LOG_MORE
			if (ret < 0) {
				SENINF_SEC_LOG("-- checked none,ret < 0/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)(unsigned int)ret, outmux, tag, outmux_tag_vcdt_value);
			} else {
				SENINF_SEC_LOG("-- checked none,ret/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)ret, outmux, tag, outmux_tag_vcdt_value);
			}
			SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
		#endif
		}
		break;
	case SENINF_OUTMUX4:
		for (tag = CMASV_TAG_MIN; tag <= CMASV_TAG_MAX; tag++) {
			switch(tag) {
			case 0:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_0],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_0],
					&outmux_tag_vcdt_value);
				break;
			case 1:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_1],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_1],
					&outmux_tag_vcdt_value);
				break;
			case 2:
				ret_err |= SECIO_READ(
					gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_2],
					gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_4_TAG_VCDT_FILT_2],
					&outmux_tag_vcdt_value);
				break;
			}

			if (ret_err != SENINF_RETURN_SUCCESS) {
				SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
				return SENINF_RETURN_ERROR;
			}

			outmux_tag_en = outmux_tag_vcdt_value & 0x1;
			outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
			if (outmux_tag_en &&
				((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
				ret = SENINF_RETURN_SUCCESS;
				SENINF_SEC_LOG("-- checked,ret/outmux/tag/outmux_tag_vcdt_value:",
					ret, outmux, tag, outmux_tag_vcdt_value);
				SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
					outmux_tag_en, outmux_tag_dt_value);
				break;
			}
		#if LOG_MORE
			if (ret < 0) {
				SENINF_SEC_LOG("-- checked none,ret < 0/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)(unsigned int)ret, outmux, tag, outmux_tag_vcdt_value);
			} else {
				SENINF_SEC_LOG("-- checked none,ret/outmux/tag/outmux_tag_vcdt_value:",
					(unsigned long long)ret, outmux, tag, outmux_tag_vcdt_value);
			}
			SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
		#endif
		}
		break;
	case SENINF_OUTMUX5:
		ret_err |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_5_TAG_VCDT_FILT_0],
			&outmux_tag_vcdt_value);

		if (ret_err != SENINF_RETURN_SUCCESS) {
			SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
			return SENINF_RETURN_ERROR;
		}
		outmux_tag_en = outmux_tag_vcdt_value & 0x1;
		outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
		if (outmux_tag_en &&
			((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
			ret = SENINF_RETURN_SUCCESS;
			SENINF_SEC_LOG("-- checked,ret/outmux/outmux_tag_vcdt_value:",
				ret, outmux, outmux_tag_vcdt_value);
			SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
			break;
		}
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("-- checked none,ret < 0/outmux/outmux_tag_vcdt_value:",
				(unsigned long long)(unsigned int)ret, outmux, outmux_tag_vcdt_value);
		} else {
			SENINF_SEC_LOG("-- checked none,ret/outmux/outmux_tag_vcdt_value:",
				(unsigned long long)ret, outmux, outmux_tag_vcdt_value);
		}
		SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
			outmux_tag_en, outmux_tag_dt_value);
	#endif
		break;
	case SENINF_OUTMUX6:
		ret_err |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_6_TAG_VCDT_FILT_0],
			&outmux_tag_vcdt_value);

		if (ret_err != SENINF_RETURN_SUCCESS) {
			SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
			return SENINF_RETURN_ERROR;
		}
		outmux_tag_en = outmux_tag_vcdt_value & 0x1;
		outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
		if (outmux_tag_en &&
			((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
			ret = SENINF_RETURN_SUCCESS;
			SENINF_SEC_LOG("-- checked,ret/outmux/outmux_tag_vcdt_value:",
				ret, outmux, outmux_tag_vcdt_value);
			SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
			break;
		}
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("-- checked none,ret < 0/outmux/outmux_tag_vcdt_value:",
				(unsigned long long)(unsigned int)ret, outmux, outmux_tag_vcdt_value);
		} else {
			SENINF_SEC_LOG("-- checked none,ret/outmux/outmux_tag_vcdt_value:",
				(unsigned long long)ret, outmux, outmux_tag_vcdt_value);
		}
		SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
			outmux_tag_en, outmux_tag_dt_value);
	#endif
		break;
	case SENINF_OUTMUX7:
		ret_err |= SECIO_READ(
			gseninf_drv_reg_base[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_0],
			gseninf_drv_reg_addr[SENINF_ROOT_SECURE_OUTMUX_7_TAG_VCDT_FILT_0],
			&outmux_tag_vcdt_value);

		if (ret_err != SENINF_RETURN_SUCCESS) {
			SENINF_SEC_LOG("REG fail,tag/ret_err:", tag, ret_err);
			return SENINF_RETURN_ERROR;
		}
		outmux_tag_en = outmux_tag_vcdt_value & 0x1;
		outmux_tag_dt_value = (outmux_tag_vcdt_value >> 16) & 0x3F;
		if (outmux_tag_en &&
			((outmux_tag_dt_value >= 0x28) && (outmux_tag_dt_value <= 0x2F))) {
			ret = SENINF_RETURN_SUCCESS;
			SENINF_SEC_LOG("-- checked,ret/outmux/outmux_tag_vcdt_value:",
				ret, outmux, outmux_tag_vcdt_value);
			SENINF_SEC_LOG("-- checked,outmux_tag_en/outmux_tag_dt_value:",
				outmux_tag_en, outmux_tag_dt_value);
			break;
		}
	#if LOG_MORE
		if (ret < 0) {
			SENINF_SEC_LOG("-- checked none,ret < 0/outmux/outmux_tag_vcdt_value:",
				(unsigned long long)(unsigned int)ret, outmux, outmux_tag_vcdt_value);
		} else {
			SENINF_SEC_LOG("-- checked none,ret/outmux/outmux_tag_vcdt_value:",
				(unsigned long long)ret, outmux, outmux_tag_vcdt_value);
		}
		SENINF_SEC_LOG("-- checked none,outmux_tag_en/outmux_tag_dt_value:",
			outmux_tag_en, outmux_tag_dt_value);
	#endif
		break;
	default:
		SENINF_SEC_LOG("invalid,outmux:", outmux);
		break;
	}

	SENINF_SEC_LOG("--");

	return ret;
}
#endif

SENINF_RETURN seninf_auth(struct Seninf_tee_reg *preg, uint64_t pa)
{
#undef FUNC
#define FUNC "[seninf_auth]"

	SENINF_SEC_LOG("++");

	SENINF_RETURN ret = SENINF_RETURN_SUCCESS;
#ifdef HW_PORT_NOT_RDY
#else
#ifndef SENINF_UT
	struct SecMgr_CamInfo *sensor_check = NULL;
	void *chk_va = get_chk_va();
#endif
#endif
#ifdef SENINF_UT
	uint32_t seninf_ut_outmux = 0;
#endif
	bool has_secured_path = false;
	uint32_t target_outmux = 0;

#ifdef DAPC_EN
	ret = (SENINF_RETURN)seninf_dapc_lock();

	if (ret != SENINF_RETURN_SUCCESS) {
		SENINF_SEC_LOG("seninf dapc lock error!ret:", ret);
		return SENINF_RETURN_ERROR;
	}
#else
	if (g_seninf_lock_flag) {
		SENINF_SEC_LOG("has secure already,g_seninf_lock_flag/ret:",
			g_seninf_lock_flag, ret);
		return ret;
	}
#endif

#if LOG_MORE
#ifdef HW_PORT_NOT_RDY
#else
	uint32_t *pregister = (uint32_t *)preg;

	for (uint32_t k = 0; k < sizeof(struct Seninf_tee_reg) / sizeof(uint32_t); k++)
		SENINF_SEC_LOG("k/reg:", k, pregister[k]);
#endif
#endif

#if DUMP_MORE
#ifdef HW_PORT_NOT_RDY
#else
	for (uint32_t j = 0; j < SENINF_OUTMUX_NUM; j++) {
		struct Seninf_tee_reg_outmux *preg_outmux = preg->seninf_outmux;

		preg_outmux += j;
		SENINF_SEC_LOG("j/preg_outmux/SENINF_TEE_OUTMUX_SRC_SEL:",
			j, preg_outmux, preg_outmux->SENINF_TEE_OUTMUX_SRC_SEL);
	}
#endif
#endif

#ifdef HW_PORT_NOT_RDY
#ifdef SENINF_UT
	SENINF_SEC_LOG("seninf_ut_outmux:", seninf_ut_outmux);
#endif
#else
	for (int i = 0; i < SENINF_OUTMUX_NUM; i++) {
		if (!seninf_auth_is_outmux_en(preg, (enum Seninf_outmux_enum)i))
			continue;

		enum Seninf_async_enum seninf = seninf_auth_get_async(preg, (enum Seninf_outmux_enum)i);
		enum Custom_cfg_secure secure = sensor_cfg_sec_from_seninf(seninf);

		if (secure == CUSTOM_CFG_SECURE_NONE)
			continue;

		ret = seninf_check_outmux_dt((enum Seninf_outmux_enum)i);  // input outmux id

		if (ret) {  // check fail
			/* Non RAW path */
			SENINF_SEC_LOG("dt mismatch,i/seninf_outmux:", i, (enum Seninf_outmux_enum)i);
		} else {  // check pass
			{
				uint32_t tmp_count = g_count + 1U;

				if (tmp_count > g_count)
					g_count = tmp_count;
				else
					SENINF_SEC_LOG("g_count overflow detected");
			}
		#ifdef SENINF_UT
			seninf_ut_outmux = i;
			SENINF_SEC_LOG("seninf_ut_outmux:", seninf_ut_outmux);
		#endif
			has_secured_path = true;
			SENINF_SEC_LOG("dt match,g_count:", g_count);
		#ifndef DAPC_EN
			g_preg_va = preg;
			ret = (SENINF_RETURN)seninf_lock_exclude_enable(
				preg, seninf, (enum Seninf_outmux_enum)i);
		#endif
		}
		if (ret < 0) {
			SENINF_SEC_LOG("i/secure/seninf_outmux/ret < 0:",
				i, secure, (enum Seninf_outmux_enum)i,
				(unsigned long long)(unsigned int)ret);
		} else {
			SENINF_SEC_LOG("i/secure/seninf_outmux/ret:",
				i, secure, (enum Seninf_outmux_enum)i,
				(unsigned long long)ret);
		}
	}
#endif

#ifndef SENINF_UT
	sensor_check = (struct SecMgr_CamInfo *)chk_va;

	SENINF_SEC_LOG("P1 secure status/tg value:",
		sensor_check->Sec_status, sensor_check->SecTG);
	if (sensor_check->SecTG > (UINT_MAX - SENINF_AUTH_CAM_MIN)) {
		SENINF_SEC_LOG("Warning: SecTG + SENINF_AUTH_CAM_MIN overflow");
		return SENINF_RETURN_ERROR;
	} else {
		target_outmux = sensor_check->SecTG + SENINF_AUTH_CAM_MIN;
	}
#else
	target_outmux = seninf_ut_outmux;
	SENINF_SEC_LOG("target_outmux:", target_outmux);
#endif

#ifdef HW_PORT_NOT_RDY
#ifdef SENINF_UT
	ret = SENINF_RETURN_SUCCESS;
	has_secured_path = true;
#endif
#else
	ret = SENINF_RETURN_ERROR;

	if ((g_count == 2) && ((target_outmux >= SENINF_AUTH_CAM_MIN) &&
		(target_outmux <= SENINF_AUTH_CAM_MAX))) {
		ret = SENINF_RETURN_SUCCESS;
	}
#ifdef SENINF_UT
	if ((g_count == 1) && ((target_outmux >= SENINF_OUTMUX0) &&
		(target_outmux <= SENINF_OUTMUX_NUM))) {
		ret = SENINF_RETURN_SUCCESS;
	}
#else
	if ((g_count == 1) && ((target_outmux > SENINF_OUTMUX0) &&
		(target_outmux <= SENINF_OUTMUX_NUM))) {
		ret = SENINF_RETURN_SUCCESS;
	}
#endif

	SENINF_SEC_LOG("g_count/target_outmux:", g_count, target_outmux);
	ret = (ret == SENINF_RETURN_SUCCESS && has_secured_path) ?
		ret : SENINF_RETURN_ERROR;
#endif

#ifndef SENINF_UT
	ApiISPGetSecureState(pa, sensor_check, ret);
#else
	if (pa != sensor_check_value) {
		SENINF_SEC_LOG("pa error!");
		ret = SENINF_RETURN_ERROR;
	}
#endif
	if (ret < 0) {
		SENINF_SEC_LOG("-- has_secured_path/ret < 0:",
			has_secured_path, (unsigned long long)(unsigned int)ret);
	} else {
		SENINF_SEC_LOG("-- has_secured_path/ret:",
			has_secured_path, (unsigned long long)ret);
	}

	return ret;
}
