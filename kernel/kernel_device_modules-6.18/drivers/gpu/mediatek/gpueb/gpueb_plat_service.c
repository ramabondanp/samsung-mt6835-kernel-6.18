// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019 MediaTek Inc.
 */

/**
 * @file    gpueb_ipi.c
 * @brief   IPI init flow for gpueb
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/slab.h>
#include <linux/proc_fs.h>
#include <linux/platform_device.h>
#include <linux/regulator/consumer.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/uaccess.h>
#include <linux/random.h>
#include <linux/seq_file.h>
#include <linux/pm_runtime.h>
#include <mboot_params.h>

#include "gpueb_ipi.h"
#include "gpueb_plat_service.h"
#include "gpueb_helper.h"
#include "gpueb_reserved_mem.h"
#include "gpueb_sysfs.h"
#include "gpueb_logger.h"

// MTK common IPI/MBOX
#include <linux/soc/mediatek/mtk_tinysys_ipi.h>
#include <linux/soc/mediatek/mtk-mbox.h>


static unsigned int plt_in_msg;
static int channel_id = 0;

static ssize_t gpueb_alive_show(struct device *kobj, struct device_attribute *attr, char *buf)
{
	struct plt_msg_s msg_data;
	int ret;

	msg_data.cmd = 0xDEAD;

	ret = mtk_ipi_send_compl_to_gpueb(channel_id, IPI_SEND_WAIT,
		(void *)&msg_data, sizeof(msg_data)/MBOX_SLOT_SIZE, IPI_TIMEOUT_MS);
	if (unlikely(ret != IPI_ACTION_DONE)) {
		gpueb_log_e(GPUEB_TAG, "GPUEB alive IPI Fail: %d",ret);
		return snprintf(buf, PAGE_SIZE, "%s\n", "Dead: IPI timeout");
	}

	return snprintf(buf, PAGE_SIZE, "%s\n", plt_in_msg ? "Alive" : "Dead");
}

DEVICE_ATTR_RO(gpueb_alive);

int gpueb_plat_service_init(void)
{
	int ret = 0;
	phys_addr_t phys_addr, virt_addr, mem_sz;
	struct plt_msg_s msg_data;
	struct plt_ctrl_s *plt_ctl;
	unsigned int last_ofs;
	unsigned int *mark;
	unsigned char *b;
#if IS_ENABLED(CONFIG_MTK_TINYSYS_GPUEB_LOGGER_SUPPORT)
	unsigned int last_sz;
#endif

	if (gpueb_sysfs_init()) {
		gpueb_log_e(GPUEB_TAG, "Sysfs Init Failed");
		goto error;
	}

	channel_id = gpueb_get_send_PIN_ID_by_name("IPI_ID_PLATFORM");
	if (channel_id == -1) {
		gpueb_log_e(GPUEB_TAG, "get channel ID fail!");
		goto error;
	}

	ret = mtk_ipi_register(get_gpueb_ipidev(), channel_id, NULL, NULL, &plt_in_msg);
	if (ret != IPI_ACTION_DONE) {
		gpueb_log_e(GPUEB_TAG, "ipi register fail: id=%d, ret=%d", channel_id, ret);
		goto error;
	}

	ret = gpueb_sysfs_create_file(&dev_attr_gpueb_alive);
	if (unlikely(ret != 0))
		goto error;

	if (!g_gpueb_logger_support) {
		gpueb_log_i(GPUEB_TAG, "gpueb-logger-support = 0");
		return 0;
	}

	phys_addr = gpueb_get_reserve_mem_phys(MEM_ID_LOGGER);
	if (phys_addr == 0) {
		gpueb_log_e(GPUEB_TAG, "Can't get logger phys mem");
		goto error;
	}

	virt_addr = gpueb_get_reserve_mem_virt(MEM_ID_LOGGER);
	if (virt_addr == 0) {
		gpueb_log_e(GPUEB_TAG, "Can't get logger virt mem");
		goto error;
	}

	mem_sz = gpueb_get_reserve_mem_size(MEM_ID_LOGGER);
	if (mem_sz == 0) {
		gpueb_log_e(GPUEB_TAG, "Can't get logger mem size");
		goto error;
	}

	b = (unsigned char *) (uintptr_t)virt_addr;
	for (last_ofs = 0; last_ofs < sizeof(*plt_ctl); last_ofs++)
		b[last_ofs] = 0x0;

	mark = (unsigned int *) (uintptr_t)virt_addr;
	*mark = PLT_LOG_INIT;
	mark = (unsigned int *) ((unsigned char *) (uintptr_t)
		virt_addr + mem_sz - 4);
	*mark = PLT_LOG_INIT;

	plt_ctl = (struct plt_ctrl_s *) (uintptr_t)virt_addr;
	plt_ctl->magic = PLT_LOG_INIT;
	plt_ctl->size = sizeof(*plt_ctl);
	plt_ctl->mem_sz = mem_sz;

	last_ofs = plt_ctl->size;
	gpueb_log_d(GPUEB_TAG, "after plt, ofs=%u", last_ofs);

#if IS_ENABLED(CONFIG_MTK_TINYSYS_GPUEB_LOGGER_SUPPORT)
	plt_ctl->logger_ofs = last_ofs;
	last_sz = gpueb_logger_init(virt_addr + last_ofs, mem_sz - last_ofs);

	if (last_sz == 0) {
		gpueb_log_e(GPUEB_TAG, "gpueb_logger_init return fail");
		goto error;
	}

	last_ofs += last_sz;
	gpueb_log_d(GPUEB_TAG, "after plt, ofs=%u", last_ofs);
#endif

	msg_data.cmd = PLT_LOG_INIT;
	msg_data.u.ctrl.phys = phys_addr;
	msg_data.u.ctrl.size = mem_sz;

	ret = mtk_ipi_send_compl_to_gpueb(channel_id, IPI_SEND_WAIT,
		(void *)&msg_data, sizeof(msg_data)/MBOX_SLOT_SIZE, IPI_TIMEOUT_MS);
	if (unlikely(ret != IPI_ACTION_DONE)) {
		gpueb_log_e(GPUEB_TAG, "GPUEB Logger Init IPI Fail: %d",ret);
		goto error;
	}

#if IS_ENABLED(CONFIG_MTK_TINYSYS_GPUEB_LOGGER_SUPPORT)
	ret = gpueb_logger_init_done();
	if (unlikely(ret != 0)) {
		gpueb_log_e(GPUEB_TAG, "GPUEB Logger Init Done Fail: %d", ret);
	}
#endif

	return 0;

error:
	return -1;
}
