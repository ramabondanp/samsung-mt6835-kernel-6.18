/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __ADAPTOR_CORE_SENSOR_CONSOLE_H__
#define __ADAPTOR_CORE_SENSOR_CONSOLE_H__

#include <linux/mutex.h>
#include <linux/device.h>
#include "adaptor.h"
#include "adaptor-core.h"

/* Sensor console command */
/* find /sys/devices/platform/ -type f -name sensor_console */

/* cat /sys/devices/platform/soc/soc:adaptor-core/sensor_console */

/* echo "<sensor_idx>,<slave_addr>,<ops>,<reg_addr>,<reg_data>,<reg_addr_type>,<reg_data_type>" */
/* echo "0,0xffff,w--,0x0100,0x0000,2,2" > /sys/devices/platform/soc/soc:adaptor-core/sensor_console */
/* echo "0,0xffff,r--,0x0100,0x0000,2,2" > /sys/devices/platform/soc/soc:adaptor-core/sensor_console */
/* echo "0,0xffff,wr-,0x0100,0x0000,2,2" > /sys/devices/platform/soc/soc:adaptor-core/sensor_console */

/* I2C register operation types */
enum ADAPTOR_SENSOR_REG_TYPE {
	ADAPTOR_SENSOR_REG_TYPE_BYTE = 1,
	ADAPTOR_SENSOR_REG_TYPE_WORD = 2,
	ADAPTOR_SENSOR_REG_TYPE_QWORD = 4,
};

/* I2C register operation command */
struct sensor_register_op_cmd {
	uint8_t sensor_index;   /* sensor index to use */
	uint16_t slave_addr;    /* -1 means use sensor's default address */
	uint8_t reg_operation;  /* 'r' for read, 'w' for write, 'x' for write-read */
	uint32_t reg_addr;
	uint32_t reg_data;
	uint8_t reg_addr_type;  /* byte, word, or qword */
	uint8_t reg_data_type;  /* byte, word, or qword */
};

/* Console command IDs */
enum sensor_console_cmd_id {
	SENSOR_CON_CMD_LIST_SENSORS = 1,
	SENSOR_CON_CMD_SELECT_SENSOR = 2,
	SENSOR_CON_CMD_LOG_CTRL = 42,
};

/* Command history structure */
#define SENSOR_CONSOLE_CMD_MAX_LEN 256
#define SENSOR_CONSOLE_RESULT_MAX_LEN 512

struct sensor_console_cmd_history {
	char last_command[SENSOR_CONSOLE_CMD_MAX_LEN];
	char last_result[SENSOR_CONSOLE_RESULT_MAX_LEN];
	unsigned long long timestamp_ns;
	uint8_t last_sensor_index;
};

/* Console manager structure */
struct sensor_console_mgr_st {
	unsigned int is_init;
	unsigned int log_ctrl;
};

/* Global sensor context structure */
struct adaptor_core_global_sensor_ctx {
	struct adaptor_ctx *adaptor_ctxs[MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM];
	struct mutex sensor_mutex;
	struct sensor_register_op_cmd current_op_cmd;
	struct sensor_console_cmd_history cmd_history;
	unsigned int is_initialized;
};

/* Time function declaration */
extern unsigned long long ktime_get_ns(void);

/* Function declarations */
int adaptor_core_sensor_console_init(void);
void adaptor_core_sensor_console_exit(void);
int adaptor_core_sensor_console_create_device_file(struct device *dev);
void adaptor_core_sensor_console_remove_device_file(struct device *dev);
int adaptor_core_sensor_console_register_ctx(struct adaptor_ctx *ctx);
void adaptor_core_sensor_console_unregister_ctx(struct adaptor_ctx *ctx);

#endif /* __ADAPTOR_CORE_SENSOR_CONSOLE_H__ */
