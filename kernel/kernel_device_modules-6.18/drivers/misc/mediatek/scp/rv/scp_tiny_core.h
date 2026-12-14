/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2025 MediaTek Inc.
 *
 * tinySDK Core Layer API
 * Provides kernel-space API for other drivers to communicate with SCP
 */

#ifndef __SCP_TINY_CORE_H__
#define __SCP_TINY_CORE_H__

#include <linux/types.h>

/* Configuration */
#define MAX_USER_ENDPOINTS          50       /* Max userspace endpoints */
#define MAX_KERNEL_CALLBACKS        32       /* Max kernel callbacks */

/* Magic number */
#define SCP_TINY_MAGIC              0x544E5954  /* "TYNT" */

/* Special endpoint IDs */
#define SCP_TINY_ENDPOINT_BROADCAST 0xFFFFFFFF
#define SCP_TINY_ENDPOINT_KERNEL    0xFFFFFFFE

/*
 * Message Type Organization
 *
 * 0x0000 - 0x00FF: System reserved (subscription, control)
 * 0x0100 - 0x0FFF: Public events (SCP → AP push, broadcast)
 * 0x1000 - 0x1FFF: Service-specific channels (AP ↔ SCP dedicated)
 * 0x2000 - 0x2FFF: Generic request-response (with target_id dispatch)
 * 0x3000 - 0xFFFF: User-defined
 */

/* 0x0000 - 0x00FF: System reserved */
#define MSG_TYPE_SUBSCRIBE          0x0001
#define MSG_TYPE_UNSUBSCRIBE        0x0002
#define MSG_TYPE_SUBSCRIBE_ACK      0x0003
#define MSG_TYPE_TINYAPP_LOAD       0x0004
#define MSG_TYPE_TINYAPP_UNLOAD     0x0005

/* 0x0100 - 0x0FFF: Public events */
#define MSG_TYPE_SENSOR_DATA        0x0100
#define MSG_TYPE_AUDIO_EVENT        0x0200

/* 0x1000 - 0x1FFF: Service-specific channels (dedicated msg_type) */
#define MSG_TYPE_eNPU_REQUEST       0x1000
#define MSG_TYPE_eNPU_RESPONSE      0x1001
#define MSG_TYPE_eNPU_MODEL_LOAD    0x1002
#define MSG_TYPE_eNPU_MODEL_UNLOAD  0x1003
#define MSG_TYPE_eNPU_MODEL_QUERY   0x1004

#define MSG_TYPE_SENSOR_REQUEST     0x1100
#define MSG_TYPE_SENSOR_RESPONSE    0x1101

#define MSG_TYPE_AUDIO_REQUEST      0x1200
#define MSG_TYPE_AUDIO_RESPONSE     0x1201

/* 0x2000 - 0x2FFF: Generic request-response (target_id-based dispatch) */
#define MSG_TYPE_REQUEST            0x2000
#define MSG_TYPE_RESPONSE           0x2001

/* SCP status */
#define SCP_TINY_CORE_UNINIT             0 /* b00 */
#define SCP_TINY_CORE_STOP               1 /* b01 */
#define SCP_TINY_CORE_START              3 /* b11*/

/* IPI message header (8 bytes) */
struct scp_tiny_ipi_msg {
	uint32_t magic;        /* SCP_TINY_MAGIC */
	uint32_t size;         /* Payload size */
};

/* Payload structure */
struct scp_tiny_payload {
	uint32_t msg_type;     /* Message type */
	uint32_t endpoint_id;  /* Target endpoint */
	uint16_t flags;        /* Reserved flags */
	uint32_t msg_id;       /* Message sequence ID */
	uint8_t data[];        /* Actual data */
} __packed;

/*
 * Generic Request/Response Payload Format
 *
 * For MSG_TYPE_REQUEST and MSG_TYPE_RESPONSE, the data[] field
 * should start with this header for target_id-based dispatch.
 */

/* SCP service IDs for generic request/response */
#define SCP_SERVICE_TEST           0x0001
#define SCP_SERVICE_SENSOR         0x0100
#define SCP_SERVICE_AUDIO          0x0200
#define SCP_SERVICE_CAMERA         0x0300
#define SCP_SERVICE_NPU            0x0400
#define SCP_SERVICE_POWER          0x0500

/* Generic request header (placed in scp_tiny_payload.data[]) */
struct scp_tiny_generic_req {
	uint16_t target_id;    /* SCP service ID (SCP_SERVICE_xxx) */
	uint16_t command;      /* Service-specific command */
	uint32_t request_id;   /* For matching response */
	uint8_t  payload[];    /* Command-specific data */
} __packed;

/* Generic response header (placed in scp_tiny_payload.data[]) */
struct scp_tiny_generic_resp {
	uint16_t target_id;    /* SCP service ID (echo from request) */
	uint16_t status;       /* 0 = success, non-zero = error code */
	uint32_t request_id;   /* Match with request */
	uint8_t  payload[];    /* Response data */
} __packed;

/*
 * Model Load/Unload Structures
 */

/* Model chunk header for large file transfer */
struct scp_tiny_model_chunk {
	uint32_t chunk_index;     /* Current chunk index (0-based) */
	uint32_t total_chunks;    /* Total number of chunks */
	uint32_t chunk_size;      /* Current chunk data size */
	uint32_t total_size;      /* Total model file size */
	uint32_t checksum;        /* CRC32 checksum of this chunk */
	char model_name[64];      /* Model identifier/name */
	uint8_t chunk_data[];     /* Chunk data (max ~32KB - header) */
} __packed;

/* Model load response */
struct scp_tiny_model_response {
	uint32_t status;          /* 0 = success, non-zero = error */
	uint32_t chunk_index;     /* Chunk index that was processed */
	char model_name[64];      /* Model name */
	char message[128];        /* Status message */
} __packed;

/* Model unload request */
struct scp_tiny_model_unload_req {
	char model_name[64];      /* Model to unload */
} __packed;

/**
 * Kernel callback function type
 *
 * @param msg_type: Message type
 * @param data: Data pointer (kernel space)
 * @param size: Data size
 * @param priv: Private data registered with callback
 */
typedef void (*scp_tiny_kernel_cb)(uint32_t msg_type, void *data,
				   uint32_t size, void *priv);

/*
 * Kernel API Functions
 */

/**
 * scp_tiny_register_kernel_callback - Register callback for msg_type
 *
 * @param msg_type: Message type to listen for
 * @param callback: Callback function
 * @param priv: Private data passed to callback
 * @param name: Callback name for debugging
 *
 * @return: 0 on success, negative on error
 *
 * Note: Called from kernel driver init
 */
int scp_tiny_register_kernel_callback(uint32_t msg_type,
				       scp_tiny_kernel_cb callback,
				       void *priv,
				       const char *name);

/**
 * scp_tiny_unregister_kernel_callback - Unregister callback
 *
 * @param msg_type: Message type
 * @param callback: Callback function to remove
 *
 * @return: 0 on success, negative on error
 */
int scp_tiny_unregister_kernel_callback(uint32_t msg_type,
					 scp_tiny_kernel_cb callback);

/**
 * scp_tiny_send_msg - Send message to SCP (core implementation)
 *
 * @param endpoint_id: Source endpoint ID
 * @param msg_type: Message type
 * @param data: Data buffer (kernel space)
 * @param size: Data size
 * @param flags: Optional flags
 * @param msg_id: Optional message ID
 *
 * @return: 0 on success, negative on error
 *
 * Note: This is blocking call, may sleep.
 */
int scp_tiny_send_msg(uint32_t endpoint_id, uint32_t msg_type,
		      const void *data, uint32_t size,
		      uint16_t flags, uint32_t msg_id);

/**
 * scp_tiny_send_msg_from_kernel - Send message to SCP from kernel driver
 *
 * @param msg_type: Message type
 * @param data: Data buffer (kernel space)
 * @param size: Data size
 *
 * @return: 0 on success, negative on error
 *
 * Note: This is blocking call, may sleep. Uses KERNEL endpoint.
 */
int scp_tiny_send_msg_from_kernel(uint32_t msg_type, const void *data,
				   uint32_t size);

/**
 * scp_tiny_send_msg_from_endpoint - Send message to SCP from specific endpoint
 *
 * @param endpoint_id: Source endpoint ID
 * @param msg_type: Message type
 * @param data: Data buffer (kernel space)
 * @param size: Data size
 * @param flags: Optional flags
 * @param msg_id: Optional message ID
 *
 * @return: 0 on success, negative on error
 *
 * Note: This is blocking call, may sleep. Used by character device layer.
 */
int scp_tiny_send_msg_from_endpoint(uint32_t endpoint_id, uint32_t msg_type,
				     const void *data, uint32_t size,
				     uint16_t flags, uint32_t msg_id);

/**
 * scp_tiny_core_get_status - Get SCP tiny core status
 *
 * @return: SCP_TINY_CORE_UNINIT/STOP/START
 */
int scp_tiny_core_get_status(void);

/**
 * scp_tiny_get_send_buf_size - Get send buffer size (from DTS scp-mem-tbl)
 *
 * @return: size of SCP_TINY_TO_MEM_ID region in bytes
 */
uint64_t scp_tiny_get_send_buf_size(void);

/*
 * Endpoint Management (for character device layer)
 */

struct scp_tiny_endpoint {
	uint32_t endpoint_id;
	bool used;
	pid_t pid;
	wait_queue_head_t wait_queue;
	struct mutex lock;

	/* Read timeout configuration */
	uint32_t timeout_ms;	/* 0=non-block, 0xffffffff=infinite, others=timeout */

	/* Message queue */
	struct {
		struct scp_tiny_payload *msgs[8];
		uint32_t sizes[8];	/* Data size for each message */
		uint32_t head;
		uint32_t tail;
		uint32_t count;
	} msg_queue;
};

/**
 * scp_tiny_alloc_endpoint - Allocate endpoint for userspace
 *
 * @return: endpoint_id or 0xFFFFFFFF on error
 *
 * Note: Called when userspace opens device
 */
uint32_t scp_tiny_alloc_endpoint(void);

/**
 * scp_tiny_free_endpoint - Free endpoint
 *
 * @param endpoint_id: Endpoint ID to free
 *
 * Note: Called when userspace closes device
 */
void scp_tiny_free_endpoint(uint32_t endpoint_id);

/**
 * scp_tiny_endpoint_wait_msg - Wait for message on endpoint
 *
 * @param endpoint_id: Endpoint ID
 * @param msg: Pointer to receive message pointer
 * @param size: Pointer to receive data size
 * @param timeout_ms: Timeout in milliseconds
 *                    0 = non-blocking
 *                    0xFFFFFFFF = infinite wait
 *                    others = timeout in ms
 *
 * @return: 0 on success, negative on error
 *
 * Note: Caller must kfree() the returned message
 */
int scp_tiny_endpoint_wait_msg(uint32_t endpoint_id,
				struct scp_tiny_payload **msg,
				uint32_t *size,
				uint32_t timeout_ms);

/**
 * scp_tiny_core_init - Initialize core layer
 *
 * @return: 0 on success, negative on error
 *
 * Note: Called from module init
 */
int scp_tiny_core_init(void);

/**
 * scp_tiny_core_exit - Cleanup core layer
 *
 * Note: Called from module exit
 */
void scp_tiny_core_exit(void);

#endif /* __SCP_TINY_CORE_H__ */
