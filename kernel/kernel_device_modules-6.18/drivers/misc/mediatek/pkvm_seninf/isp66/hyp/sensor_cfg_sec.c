// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include "pkvm_seninf_hyp.h"
#include "secure_port.h"
#include "seninf_drv_csi_info.h"
#include "seninf_tee_reg.h"
#include "sensor_cfg_sec.h"

#undef PFX
#define PFX "[sensor_cfg_sec]"

unsigned int g_multi_secure_csi_port_front = CUSTOM_CFG_CSI_PORT_NONE;
unsigned int g_multi_secure_csi_port_rear = CUSTOM_CFG_CSI_PORT_NONE;
unsigned int g_single_secure_csi_port = CUSTOM_CFG_CSI_PORT_NONE;

int sensor_cfg_multi_sec_port_front(enum Custom_cfg_csi_port secure_port)
{
#undef FUNC
#define FUNC "[sensor_cfg_multi_sec_port_front]"

	SENINF_SEC_LOG("++");

	if (secure_port >= CUSTOM_CFG_CSI_PORT_MAX_NUM) {
		g_multi_secure_csi_port_front = CUSTOM_CFG_CSI_PORT_NONE;
		SENINF_SEC_LOG("[ERROR] input secure_port/g_multi_secure_csi_port_front:",
			(unsigned long long)secure_port,
			(unsigned long long)g_multi_secure_csi_port_front);
		return -1;
	}
	g_multi_secure_csi_port_front = secure_port;
	SENINF_SEC_LOG("-- input secure_port/g_multi_secure_csi_port_front:",
		(unsigned long long)secure_port,
		(unsigned long long)g_multi_secure_csi_port_front);

	return 0;
}

int sensor_cfg_multi_sec_port_rear(enum Custom_cfg_csi_port secure_port)
{
#undef FUNC
#define FUNC "[sensor_cfg_multi_sec_port_rear]"

	SENINF_SEC_LOG("++");

	if (secure_port >= CUSTOM_CFG_CSI_PORT_MAX_NUM) {
		g_multi_secure_csi_port_rear = CUSTOM_CFG_CSI_PORT_NONE;
		SENINF_SEC_LOG("[ERROR] input secure_port/g_multi_secure_csi_port_rear:",
			(unsigned long long)secure_port,
			(unsigned long long)g_multi_secure_csi_port_rear);
		return -1;
	}
	g_multi_secure_csi_port_rear = secure_port;
	SENINF_SEC_LOG("-- input secure_port/g_multi_secure_csi_port_rear:",
		(unsigned long long)secure_port,
		(unsigned long long)g_multi_secure_csi_port_rear);

	return 0;
}

int sensor_cfg_single_sec_port(enum Custom_cfg_csi_port secure_port)
{
#undef FUNC
#define FUNC "[sensor_cfg_single_sec_port]"

	SENINF_SEC_LOG("++");

	if (secure_port >= CUSTOM_CFG_CSI_PORT_MAX_NUM) {
		g_single_secure_csi_port = CUSTOM_CFG_CSI_PORT_NONE;
		SENINF_SEC_LOG("[ERROR] input secure_port/g_single_secure_csi_port:",
			(unsigned long long)secure_port,
			(unsigned long long)g_single_secure_csi_port);
		return -1;
	}
	g_single_secure_csi_port = secure_port;
	SENINF_SEC_LOG("-- input secure_port/g_single_secure_csi_port:",
		(unsigned long long)secure_port,
		(unsigned long long)g_single_secure_csi_port);

	return 0;
}

enum Custom_cfg_secure sensor_cfg_sec_from_seninf(enum Seninf_async_enum seninf)
{
#undef FUNC
#define FUNC "[sensor_cfg_sec_from_seninf]"

	SENINF_SEC_LOG("++");

	int i = 0;
	struct Seninf_csi_info *pcsi_info = NULL;

	for (i = 0; i < CUSTOM_CFG_CSI_PORT_MAX_NUM; i++) {
		if (seninfCSITypeInfo[i].seninf == seninf) {
			pcsi_info = &seninfCSITypeInfo[i];
			break;
		}
	}
	if (pcsi_info == NULL || pcsi_info->port >= CUSTOM_CFG_CSI_PORT_MAX_NUM ||
		pcsi_info->port < CUSTOM_CFG_CSI_PORT_0)
		return CUSTOM_CFG_SECURE_NONE;

#ifdef MULTI_SENSOR_INDIVIDUAL_SUPPORT
	SENINF_SEC_LOG("ISP66 MULTI,port/front/rear:",
		(unsigned long long)pcsi_info->port,
		(unsigned long long)g_multi_secure_csi_port_front,
		(unsigned long long)g_multi_secure_csi_port_rear);

	if (g_multi_sensor_individual_flag &&
		(g_multi_sensor_current_port < 0 ||
		(unsigned int)g_multi_sensor_current_port != pcsi_info->port)) {
		SENINF_SEC_LOG("[ERROR] support one secure cam at the same time");
		SENINF_SEC_LOG("port/ind_flag/cur_port:",
			(unsigned long long)pcsi_info->port,
			(unsigned long long)(unsigned int)g_multi_sensor_individual_flag,
			(unsigned long long)(unsigned int)g_multi_sensor_current_port);
		return CUSTOM_CFG_SECURE_NONE;
	}

	if (pcsi_info->port == g_multi_secure_csi_port_front ||
		pcsi_info->port == g_multi_secure_csi_port_rear) {
		if (g_multi_sensor_individual_flag < 0) {
			if (g_multi_sensor_current_port < 0) {
				SENINF_SEC_LOG("++ port/ind_flag < 0/cur_port < 0:",
					(unsigned long long)pcsi_info->port,
					(unsigned long long)(unsigned int)g_multi_sensor_individual_flag,
					(unsigned long long)(unsigned int)g_multi_sensor_current_port);
			} else {
				SENINF_SEC_LOG("++ port/ind_flag < 0/cur_port:",
					(unsigned long long)pcsi_info->port,
					(unsigned long long)(unsigned int)g_multi_sensor_individual_flag,
					(unsigned long long)g_multi_sensor_current_port);
			}
		} else {
			if (g_multi_sensor_current_port < 0) {
				SENINF_SEC_LOG("++ port/ind_flag/cur_port < 0:",
					(unsigned long long)pcsi_info->port,
					(unsigned long long)g_multi_sensor_individual_flag,
					(unsigned long long)(unsigned int)g_multi_sensor_current_port);
			} else {
				SENINF_SEC_LOG("++ port/ind_flag/cur_port:",
					(unsigned long long)pcsi_info->port,
					(unsigned long long)g_multi_sensor_individual_flag,
					(unsigned long long)g_multi_sensor_current_port);
			}
		}
		g_multi_sensor_individual_flag = 1;
		g_multi_sensor_current_port = pcsi_info->port;
		SENINF_SEC_LOG("-- port/ind_flag/cur_port:",
			(unsigned long long)pcsi_info->port,
			(unsigned long long)(unsigned int)g_multi_sensor_individual_flag,
			(unsigned long long)(unsigned int)g_multi_sensor_current_port);
		return CUSTOM_CFG_SECURE_M0;
	}
#else
	SENINF_SEC_LOG("-- ISP66 SINGLE,pcsi_info->port/g_single_secure_csi_port:",
		(unsigned long long)pcsi_info->port,
		(unsigned long long)g_single_secure_csi_port);

	if (pcsi_info->port == g_single_secure_csi_port)
		return CUSTOM_CFG_SECURE_M0;
#endif

	return CUSTOM_CFG_SECURE_NONE;
}
