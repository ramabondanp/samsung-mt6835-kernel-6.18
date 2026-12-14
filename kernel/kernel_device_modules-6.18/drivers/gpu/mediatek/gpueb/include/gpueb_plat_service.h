/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __GPUEB_PLAT_SERVICE_H__
#define __GPUEB_PLAT_SERVICE_H__

struct plt_msg_s {
	unsigned int cmd;
	union {
		struct {
			unsigned int phys;
			unsigned int size;
		} ctrl;
		struct {
			unsigned int enable;
		} logger;
	} u;
};

struct plt_ctrl_s {
	unsigned int magic;
	unsigned int size;
	unsigned int mem_sz;
#if IS_ENABLED(CONFIG_MTK_TINYSYS_GPUEB_LOGGER_SUPPORT)
	unsigned int logger_ofs;
#endif
};

int gpueb_plat_service_init(void);

#endif /* __GPUEB_PLAT_SERVICE_H__ */
