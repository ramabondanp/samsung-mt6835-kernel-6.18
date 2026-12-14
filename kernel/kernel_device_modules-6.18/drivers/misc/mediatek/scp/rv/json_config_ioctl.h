/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2026 MediaTek Inc.
 */

#ifndef JSON_CONFIG_IOCTL_H
#define JSON_CONFIG_IOCTL_H

#include <linux/ioctl.h>
#include <linux/soc/mediatek/mtk_tinysys_ipi.h>
#include "json_config.h"

#define MAGIC_VAL   (0xCAFEBB)

struct json_config_file_info {
	char name[MAX_FILENAME_LEN];
};

struct json_config_register_files_req {
	uint32_t magic;
	size_t proc_file_count[MAX_PROC];
	struct json_config_file_info proc_files[MAX_PROC][MAX_PROC_FILES];
};

struct json_config_file_content {
	uint32_t magic;
	char name[MAX_FILENAME_LEN];
	enum json_config_proc proc_id;
	void __user *data;
	size_t size;
};

struct json_config_finish_register {
	uint32_t magic;
	size_t proc_file_count[MAX_PROC];
};

struct json_config_update_req {
	uint32_t magic;
	char name[MAX_FILENAME_LEN];
	enum json_config_proc proc_id;
};

struct json_config_finish_update {
	uint32_t magic;
	char name[MAX_FILENAME_LEN];
	int success;
};

enum json_config_state {
	JSON_CONFIG_INITED = 1,      /* Driver initialized, ready for registration */
	JSON_CONFIG_REGISTERING = 2, /* Daemon is registering files */
	JSON_CONFIG_READY = 3,       /* Registration complete, ready for operation */
	JSON_CONFIG_UPDATING = 4,    /* Update in progress */
};

#define JSON_CONFIG_IOC_MAGIC 'N'
#define JSON_CONFIG_IOCTL_REGISTER_FILES _IOW(JSON_CONFIG_IOC_MAGIC, 1, struct json_config_register_files_req)
#define JSON_CONFIG_IOCTL_WRITE_FILE_DATA _IOW(JSON_CONFIG_IOC_MAGIC, 2, struct json_config_file_content)
#define JSON_CONFIG_IOCTL_FINISH_REGISTER _IOW(JSON_CONFIG_IOC_MAGIC, 3, struct json_config_finish_register)
#define JSON_CONFIG_IOCTL_GET_UPDATE_REQ _IOWR(JSON_CONFIG_IOC_MAGIC, 4, struct json_config_update_req)
#define JSON_CONFIG_IOCTL_READ_FILE_DATA _IOWR(JSON_CONFIG_IOC_MAGIC, 5, struct json_config_file_content)
#define JSON_CONFIG_IOCTL_FINISH_UPDATE _IOW(JSON_CONFIG_IOC_MAGIC, 6, struct json_config_finish_update)

#endif // JSON_CONFIG_IOCTL_H
