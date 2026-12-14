/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef _HWROT_DCI_H_
#define _HWROT_DCI_H_

#include <linux/types.h>

#define LOOP_MAX 60

/* HWRoT TDrv Info */
#define HWROT_TDRV_UUID	{{0x79, 0x49, 0xd2, 0x80, 0x3f, 0x37, 0x4a, 0xd3,\
			  0x94, 0x47, 0x74, 0x7e, 0x75, 0x0a, 0x32, 0x63}}

int hwrot_dci_init(void);

/*
 * Command ID
 */
#define DCI_HWROT_POWER_ON  101
#define DCI_HWROT_POWER_OFF 102

/* DCI message data */
typedef uint32_t dciCommandId_t;
typedef uint32_t dciResponseId_t;
typedef uint32_t dciReturnCode_t;

/**
 * DCI command header.
 */
struct dciCommandHeader_t {
	dciCommandId_t commandId; /**< Command ID */
};

/**
 * DCI response header.
 */
struct dciResponseHeader_t {
	dciResponseId_t	responseId; /**< Response ID (Cmd_Id|RSP_ID_MASK) */
	dciReturnCode_t	returnCode; /**< Return code of command */
};

/**
 * command message.
 *
 * @param header Command/Response header
 * @param len Length of the data to process.
 */
#define CMD_LEN_MAGIC_NUM 0xF00DBABE
struct cmd_t {
	struct dciCommandHeader_t header;
	uint32_t                  len;
};

/**
 * Response structure
 */
struct rsp_t {
	struct dciResponseHeader_t header;
	uint32_t                   len;
};

struct dciMessage_t {
	union {
		struct cmd_t command;
		struct rsp_t response;
	};
};

#endif
