// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2019 MediaTek Inc.
 */

/**
 * @file    gpueb_logger.c
 * @brief   Mobile log for GPUEB
 */

#include <linux/clk.h>
#include <linux/delay.h>
#include <linux/fs.h>           /* needed by file_operations* */
#include <linux/miscdevice.h>   /* needed by miscdevice* */
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/platform_device.h>
#include <linux/pm_runtime.h>
#include <linux/poll.h>
#include <linux/proc_fs.h>
#include <linux/random.h>
#include <linux/regulator/consumer.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/timer.h>
#include <linux/uaccess.h>

#include <mboot_params.h>

// MTK common IPI/MBOX
#include <linux/soc/mediatek/mtk_tinysys_ipi.h>
#include <linux/soc/mediatek/mtk-mbox.h>

#include "gpueb_helper.h"
#include "gpueb_ipi.h"
#include "gpueb_logger.h"
#include "gpueb_plat_service.h"
#include "gpueb_reserved_mem.h"
#include "gpueb_sysfs.h"


static unsigned int gpueb_logger_inited;
static struct log_ctrl_s *gpueb_log_ctl;
static struct buffer_info_s *gpueb_buf_info;
static struct timer_list gpueb_log_timer;

static DEFINE_MUTEX(gpueb_logger_mutex);

static void gpueb_log_enable_set(unsigned int enable)
{
	struct plt_msg_s msg_data;
	int onoff, ret;
	int channel_id;

	gpueb_log_d(GPUEB_TAG, "Entry");

	if (gpueb_logger_inited) {
		channel_id = gpueb_get_send_PIN_ID_by_name("IPI_ID_PLATFORM");
		if (channel_id == -1) {
			gpueb_log_e(GPUEB_TAG, "get channel ID fail!");
			return;
		}

		onoff = enable ? 257 : 1;
		msg_data.cmd = PLT_LOG_ENABLE;
		msg_data.u.logger.enable = onoff;

		ret = mtk_ipi_send_compl_to_gpueb(channel_id, IPI_SEND_WAIT,
			(void *)&msg_data, sizeof(msg_data)/MBOX_SLOT_SIZE, IPI_TIMEOUT_MS);
		if (unlikely(ret != IPI_ACTION_DONE)) {
			gpueb_log_e(GPUEB_TAG, "GPUEB %s logger IPI Fail: (ret=%d)",
				enable ? "Enable" : "Disable", ret);
			return;
		}

		gpueb_log_ctl->enable = enable;
	}
}

ssize_t gpueb_log_read(char __user *data, size_t len)
{
	unsigned int w_pos, r_pos;
	unsigned int datalen;
	char *buf, *tmp_buf;

	gpueb_log_d(GPUEB_TAG, "Entry len=0x%zx", len);

	if (!gpueb_logger_inited) {
		gpueb_log_d(GPUEB_TAG, "!gpueb_logger_inited");
		return 0;
	}

	datalen = 0;

	mutex_lock(&gpueb_logger_mutex);

	r_pos = gpueb_buf_info->r_pos;
	w_pos = gpueb_buf_info->w_pos;

	gpueb_log_d(GPUEB_TAG, "r_pos=0x%x w_pos=0x%x", r_pos, w_pos);

	if (r_pos == w_pos) {
		gpueb_log_e(GPUEB_TAG, "Error: r_pos=0x%x w_pos=0x%x", r_pos, w_pos);
		goto error;
	}

	if (r_pos > w_pos)
		datalen = gpueb_log_ctl->buff_size - r_pos; /* not wrap */
	else
		datalen = w_pos - r_pos;

	gpueb_log_d(GPUEB_TAG, "datalen=0x%x", datalen);

	if (datalen > len)
		datalen = len;

	gpueb_log_d(GPUEB_TAG, "datalen=0x%x len=0x%zx", datalen, len);
	gpueb_log_d(GPUEB_TAG, "gpueb_log_ctl->buff_ofs=0x%x", gpueb_log_ctl->buff_ofs);

	buf = ((char *) gpueb_log_ctl) + gpueb_log_ctl->buff_ofs + r_pos;
	tmp_buf = kmalloc((size_t)len, GFP_KERNEL);
	len = datalen;

	if (tmp_buf) {
		memcpy_fromio(tmp_buf, buf, len);
		if (copy_to_user(data, tmp_buf, len))
			gpueb_log_e(GPUEB_TAG, "copy to user buf failed..");

		kfree(tmp_buf);
	} else {
		gpueb_log_e(GPUEB_TAG, "create log buffer failed..");
		goto error;
	}

	r_pos += datalen;
	if (r_pos >= gpueb_log_ctl->buff_size)
		r_pos -= gpueb_log_ctl->buff_size;

	gpueb_buf_info->r_pos = r_pos;

	gpueb_log_d(GPUEB_TAG, "gpueb_buf_info->r_pos=0x%x gpueb_buf_info->w_pos=0x%x",
		gpueb_buf_info->r_pos, gpueb_buf_info->w_pos);

error:
	mutex_unlock(&gpueb_logger_mutex);

	gpueb_log_d(GPUEB_TAG, "Exit len=0x%zx datalen=0x%x", len, datalen);

	return datalen;
}



static inline void gpueb_log_timer_add(void)
{
	gpueb_log_d(GPUEB_TAG, "Entry");

	if (gpueb_log_timer.expires == 0) {
		gpueb_log_timer.expires = jiffies + GPUEB_TIMER_TIMEOUT;
		add_timer(&gpueb_log_timer);
	}
}

unsigned int gpueb_log_poll(void)
{
	gpueb_log_d(GPUEB_TAG, "Entry");

	if (!gpueb_logger_inited)
		return 0;

	gpueb_log_d(GPUEB_TAG, "gpueb_buf_info->r_pos=0x%x gpueb_buf_info->w_pos=0x%x",
		gpueb_buf_info->r_pos, gpueb_buf_info->w_pos);
	if (gpueb_buf_info->r_pos != gpueb_buf_info->w_pos)
		return POLLIN | POLLRDNORM;

	gpueb_log_timer_add();

	return 0;
}

static void gpueb_log_timeout(struct timer_list *unused)
{
	gpueb_log_d(GPUEB_TAG, "Entry");

	gpueb_log_d(GPUEB_TAG, "gpueb_buf_info->r_pos=0x%x gpueb_buf_info->w_pos=0x%x",
		gpueb_buf_info->r_pos, gpueb_buf_info->w_pos);
	if (gpueb_buf_info->r_pos != gpueb_buf_info->w_pos) {
		gpueb_log_if_wake();
		gpueb_log_timer.expires = 0;
	} else {
		gpueb_log_timer_add();
	}
}

static ssize_t gpueb_mobile_log_show(struct device *kobj,
		struct device_attribute *attr, char *buf)
{
	unsigned int stat;

	gpueb_log_d(GPUEB_TAG, "Entry");

	stat = (gpueb_logger_inited && gpueb_log_ctl->enable) ? 1 : 0;

	return sprintf(buf, "[GPUEB] mobile log is %s\n",
			(stat == 0x1) ? "enabled" : "disabled");
}

static ssize_t gpueb_mobile_log_store(struct device *kobj,
		struct device_attribute *attr, const char *buf, size_t n)
{
	unsigned int enable;

	gpueb_log_d(GPUEB_TAG, "Entry");

	if (kstrtouint(buf, 0, &enable) != 0)
		return -EINVAL;

	mutex_lock(&gpueb_logger_mutex);
	gpueb_log_enable_set(enable);
	mutex_unlock(&gpueb_logger_mutex);

	return n;
}
DEVICE_ATTR_RW(gpueb_mobile_log);

int gpueb_logger_init(u64 start, u64 limit)
{
	unsigned int last_ofs;

	gpueb_log_d(GPUEB_TAG, "Entry");

	last_ofs = 0;

	/* Init dram ctrl table */
	gpueb_log_ctl = (struct log_ctrl_s *) start;
	gpueb_log_ctl->base = PLT_LOG_ENABLE; /* magic */
	gpueb_log_ctl->enable = 0;
	gpueb_log_ctl->size = sizeof(*gpueb_log_ctl);

	last_ofs += gpueb_log_ctl->size;
	gpueb_log_ctl->info_ofs = last_ofs;

	last_ofs += sizeof(*gpueb_buf_info);
	last_ofs = ROUNDUP(last_ofs, 4);

	/* Available dram start offset for log data */
	gpueb_log_ctl->buff_ofs = last_ofs;
	/* Buffer length for log data */
	gpueb_log_ctl->buff_size = limit - gpueb_log_ctl->buff_ofs;

	gpueb_buf_info = (struct buffer_info_s *)
		(((unsigned char *) gpueb_log_ctl) + gpueb_log_ctl->info_ofs);
	gpueb_buf_info->r_pos = 0;
	gpueb_buf_info->w_pos = 0;

	last_ofs += gpueb_log_ctl->buff_size;

	if (last_ofs > limit) {
		gpueb_log_e(GPUEB_TAG, "initial fail, last_ofs=%u, limit=%u",
			last_ofs, (unsigned int) limit);
		goto error;
	}

	return last_ofs;

error:
	gpueb_logger_inited = 0;
	gpueb_log_ctl = NULL;
	gpueb_buf_info = NULL;
	return 0;
}

int gpueb_logger_init_done(void)
{
	int ret;

	gpueb_log_d(GPUEB_TAG, "Entry");

	if (gpueb_log_ctl) {
		mutex_init(&gpueb_logger_mutex);

		ret = gpueb_sysfs_create_file(&dev_attr_gpueb_mobile_log);
		if (unlikely(ret != 0)) {
			gpueb_log_e(GPUEB_TAG, "device_create_file failed: %d", ret);
			return ret;
		}

		timer_setup(&gpueb_log_timer, &gpueb_log_timeout, 0);
		gpueb_log_timer.expires = 0;

		gpueb_logger_inited = 1;
	} else {
		gpueb_log_e(GPUEB_TAG, "gpueb_log_ctl is null");
		return -1;
	}

	return 0;
}
