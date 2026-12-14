/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2026 MediaTek Inc.
 */

#ifndef JSON_CONFIG_H
#define JSON_CONFIG_H

#include <linux/types.h>

#define SHARED_BUFFER_MAGIC 0x4A534F4E // "JSON"
#define SHARED_BUFFER_VERSION 0x00010000

// Must match AP/SCP/SAP side
#define MAX_FILENAME_LEN 32
#define MAX_PROC 2
#define MAX_PROC_FILES 25
#define JSON_FILE_CAPACITY (10 * 1000) // 10KB per file

struct file_entry {
	char     filename[MAX_FILENAME_LEN];
	__u32    status;
	__u32    offset;
	__u32    size;
	__u32    capacity;
};

enum json_config_entry_state {
	JSON_ENTRY_STATE_NOT_READY = 0,
	JSON_ENTRY_STATE_READY     = 1,
	JSON_ENTRY_STATE_INVALID   = 2,
	JSON_ENTRY_STATE_DIRTY     = 4,
	JSON_ENTRY_STATE_WRITING   = 8,
};

struct shared_buffer_header {
	__u32 magic;
	__u32 version;
	__u32 proc_file_count[MAX_PROC];
	__u32 next_free_offset;  // Next available byte in data region (dynamic allocation)
	struct file_entry proc_files[MAX_PROC][MAX_PROC_FILES];
};

// MBOX Commands
#define MP_TO_AP_CMD_BUFFER_CHECK   (0x01)
#define AP_TO_MP_CMD_BUFFER_DONE    (0x02)
#define MP_TO_AP_CMD_WRITE_REQ      (0x03)
#define AP_TO_MP_CMD_WRITE_DONE     (0x04)

#define RESP_OPT_OK                 (0)
#define RESP_OPT_ERR                (1)

struct json_config_mbox {
	uint32_t cmd:8,
		 opt:8,
		 data:16;
};

enum json_config_proc {
	JSON_CONFIG_SCP = 0,
	JSON_CONFIG_SAP = 1,
};

void json_config_init(enum json_config_proc proc_id, struct mtk_ipi_device *ipidev,
		      int ipi_id, int ipi_pin_size);
void json_config_exit(enum json_config_proc proc_id);

#endif // JSON_CONFIG_H
