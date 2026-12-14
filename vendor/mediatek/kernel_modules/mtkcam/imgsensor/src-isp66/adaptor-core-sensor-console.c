// SPDX-License-Identifier: GPL-2.0
// Copyright (c) 2019 MediaTek Inc.

#include <asm-generic/errno-base.h>
#include <linux/atomic.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/device.h>
#include <linux/string.h>
#include <linux/mutex.h>
#include <linux/slab.h>
#include <linux/kernel.h>

#include "adaptor-core.h"
#include "adaptor-core-sensor-console.h"
#include "kd_imgsensor_define_v4l2.h"

/* CUST_I2C_SUPPORT */
// #define CUST_I2C_SUPPORT

/* Logging macros */
#define SENSOR_CONSOLE_LOG_ERR(fmt, arg...) pr_info("[ERR][SENSOR_CONSOLE][%s][line %d]"fmt, __func__, __LINE__, ##arg)
#define SENSOR_CONSOLE_LOG_MSG(fmt, arg...) pr_info("[SENSOR_CONSOLE][%s]"fmt, __func__, ##arg)

/* Global variables */
static struct sensor_console_mgr_st sensor_con_mgr;
static struct adaptor_core_global_sensor_ctx g_sensor_ctx;
static unsigned int sensor_console_log_ctrl;

/* Forward declarations */
static ssize_t sensor_console_show(struct device *dev, struct device_attribute *attr, char *buf);
static ssize_t sensor_console_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count);
static int sensor_validate_and_parse_cmd(const char *cmd, struct sensor_register_op_cmd *op);
static int sensor_read_register(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op);
static int sensor_write_register(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op);

static int _sensor_console_handle_read(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op,
		char *result_buf, size_t buf_size);
static int _sensor_console_handle_write(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op,
		char *result_buf, size_t buf_size);
static int _sensor_console_handle_write_read(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op,
		char *result_buf, size_t buf_size);

/* Internal i2c_client only support sensor slave */
#ifdef CUST_I2C_SUPPORT
static int sensor_adaptor_ixc_read_register_cust(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op);
static int sensor_adaptor_ixc_write_register_cust(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op);
#else
static int sensor_adaptor_ixc_read_register(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op);
static int sensor_adaptor_ixc_write_register(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op);
#endif

/* Sysfs attribute for sensor console */
static DEVICE_ATTR_RW(sensor_console);

/* Console manager initialization and reset functions */
static void sensor_con_mgr_st_reset(void)
{
	/* Clear struct data */
	memset(&sensor_con_mgr, 0, sizeof(sensor_con_mgr));

	/* Setup init/default values */
	sensor_con_mgr.log_ctrl = 0;
}

static void sensor_con_mgr_st_init(void)
{
	if (unlikely(sensor_con_mgr.is_init)) {
		SENSOR_CONSOLE_LOG_MSG(
			"NOTICE: already init:%u, skip reset structure data\n",
			sensor_con_mgr.is_init);
		return;
	}

	sensor_con_mgr_st_reset();

	/* Mark as initialized */
	sensor_con_mgr.is_init = 1;
}

/* Command ID and value decoding functions */
static unsigned int sensor_con_mgr_decode_cmd_value(const unsigned int cmd,
	const unsigned int base, const unsigned int mod)
{
	unsigned int ret = 0;

	ret = (base != 0) ? (cmd / base) : 0;
	ret %= mod;

	return ret;
}

static enum sensor_console_cmd_id sensor_con_mgr_g_cmd_id(
	const unsigned int cmd)
{
	/* Command ID is in the first digit (base 100) */
	return (enum sensor_console_cmd_id)sensor_con_mgr_decode_cmd_value(cmd,
		100, 100);
}

static void sensor_con_mgr_s_cmd_value(const unsigned int cmd,
	unsigned int *p_val)
{
	/* Command value is in the last two digits */
	*p_val = sensor_con_mgr_decode_cmd_value(cmd, 1, 100);
}

/* Command processing function */
static void sensor_con_mgr_process_cmd(const unsigned int cmd, char *result_buf, size_t result_buf_size)
{
	enum sensor_console_cmd_id cmd_id = 0;
	unsigned int val = 0;
	int i, count = 0;
	char temp_buf[512];
	int len = 0, temp_len = 0;
	int ret_snprintf = 0;

	cmd_id = sensor_con_mgr_g_cmd_id(cmd);
	sensor_con_mgr_s_cmd_value(cmd, &val);

	switch (cmd_id) {
	case SENSOR_CON_CMD_LIST_SENSORS:
		SENSOR_CONSOLE_LOG_MSG("Listing available sensors:\n");
		len = snprintf(result_buf, result_buf_size, "Available Sensors:\n");
		if (len < 0 || len >= result_buf_size) {
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for Available Sensors\n");
			return;
		}

		mutex_lock(&g_sensor_ctx.sensor_mutex);
		for (i = 0; i < MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM; i++) {
			if (g_sensor_ctx.adaptor_ctxs[i]) {
				temp_len = snprintf(temp_buf, sizeof(temp_buf), "Sensor_idx:%d subdev:%s name:%s\n", i,
					g_sensor_ctx.adaptor_ctxs[i]->sd.name,
					g_sensor_ctx.adaptor_ctxs[i]->subdrv->name);
				if (temp_len < 0 || temp_len >= sizeof(temp_buf)) {
					SENSOR_CONSOLE_LOG_ERR("snprintf failed for sensor info\n");
					continue; /* Skip this sensor entry */
				}
				if (len + temp_len < result_buf_size - 1)
					len += snprintf(result_buf + len, result_buf_size - len, "%s", temp_buf);
				else
					SENSOR_CONSOLE_LOG_ERR("result_buf truncated for sensor info\n");

				SENSOR_CONSOLE_LOG_MSG("Sensor_idx:%d subdev:%s, sensor name: %s\n", i,
					g_sensor_ctx.adaptor_ctxs[i]->sd.name,
					g_sensor_ctx.adaptor_ctxs[i]->subdrv->name);
				count++;
			}
		}
		mutex_unlock(&g_sensor_ctx.sensor_mutex);

		temp_len = snprintf(temp_buf, sizeof(temp_buf), "Total sensors: %d", count);
		if (temp_len < 0 || temp_len >= sizeof(temp_buf))
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for temp_buf (total sensors)\n");
		else if (len + temp_len < result_buf_size - 1)
			len += snprintf(result_buf + len, result_buf_size - len, "%s", temp_buf);
		else
			SENSOR_CONSOLE_LOG_ERR("result_buf truncated for total sensors info\n");

		SENSOR_CONSOLE_LOG_MSG("Total sensors: %d\n", count);
		break;


	case SENSOR_CON_CMD_LOG_CTRL:
		sensor_console_log_ctrl = val;
		ret_snprintf = snprintf(result_buf, result_buf_size, "Set log control to %u", val);
		if (ret_snprintf < 0 || ret_snprintf >= result_buf_size)
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for log control message\n");

		SENSOR_CONSOLE_LOG_MSG("Set log control to %u\n", val);
		break;

	default:
		ret_snprintf = snprintf(result_buf, result_buf_size, "Unknown command ID: %u", cmd_id);
		if (ret_snprintf < 0 || ret_snprintf >= result_buf_size)
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for unknown command ID message\n");

		SENSOR_CONSOLE_LOG_MSG("Unknown command ID: %u\n", cmd_id);
		break;
	}
}


/* Sysfs show/store functions */
static ssize_t sensor_console_show(struct device *dev,
				 struct device_attribute *attr, char *buf)
{
	int len = 0;
	unsigned long long current_time_ns, time_diff_ns;
	unsigned long time_diff_ms;

	mutex_lock(&g_sensor_ctx.sensor_mutex);

	/* Check if we have a stored command history */
	if (g_sensor_ctx.cmd_history.last_command[0] != '\0') {
		current_time_ns = ktime_get_ns();
		time_diff_ns = current_time_ns - g_sensor_ctx.cmd_history.timestamp_ns;
		time_diff_ms = (unsigned long)(time_diff_ns / 1000000ULL); /* Convert to milliseconds */

		/* Display last command and its result only */
		len = scnprintf(buf, PAGE_SIZE,
					"=== Last Command History ===\n"
					"Command: %s\n"
					"Result: %s\n"
					"Time: %lu ms ago\n"
					"Sensor Index: %d\n"
					"================================\n",
					g_sensor_ctx.cmd_history.last_command,
					g_sensor_ctx.cmd_history.last_result,
					time_diff_ms,
					g_sensor_ctx.cmd_history.last_sensor_index);
	} else {
		/* No command history available */
		len = scnprintf(buf, PAGE_SIZE,
					"=== Sensor Console Status ===\n"
					"No command history available\n"
					"Log Control: %u\n"
					"============================\n",
					sensor_console_log_ctrl);
	}

	mutex_unlock(&g_sensor_ctx.sensor_mutex);
	return len;
}

static ssize_t sensor_console_store(struct device *dev,
				struct device_attribute *attr, const char *buf, size_t count)
{
	unsigned int cmd = 0;
	int ret = 0;
	struct adaptor_ctx *ctx = NULL;
	struct sensor_register_op_cmd op;
	char result_buf[SENSOR_CONSOLE_RESULT_MAX_LEN];
	size_t cmd_len;
	int ret_snprintf = 0;

	/* Input length validation */
	cmd_len = strnlen(buf, SENSOR_CONSOLE_CMD_MAX_LEN);
	if (cmd_len >= SENSOR_CONSOLE_CMD_MAX_LEN) {
		ret_snprintf = snprintf(result_buf, sizeof(result_buf), "ERROR: Command too long (%zu bytes)", cmd_len);
		if (ret_snprintf < 0 || ret_snprintf >= sizeof(result_buf))
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for command too long error\n");
		goto store_result;
	}

	/* Store the command */
	mutex_lock(&g_sensor_ctx.sensor_mutex);
	strncpy(g_sensor_ctx.cmd_history.last_command, buf, SENSOR_CONSOLE_CMD_MAX_LEN - 1);
	g_sensor_ctx.cmd_history.last_command[SENSOR_CONSOLE_CMD_MAX_LEN - 1] = '\0';
	g_sensor_ctx.cmd_history.timestamp_ns = ktime_get_ns();
	g_sensor_ctx.cmd_history.last_sensor_index = 0xFF; /* Initialize to invalid value */
	mutex_unlock(&g_sensor_ctx.sensor_mutex);

	/* Check if this contains commas - if so, it's an I2C register operation */
	if (strchr(buf, ',') != NULL) {
		/* This is an I2C register operation */
		ret = sensor_validate_and_parse_cmd(buf, &op);

		if (ret == 0) {
			mutex_lock(&g_sensor_ctx.sensor_mutex);

			/* Store sensor_index for display */
			g_sensor_ctx.cmd_history.last_sensor_index = op.sensor_index;

			/* Use sensor_index from command */
			if (op.sensor_index < MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM)
				ctx = g_sensor_ctx.adaptor_ctxs[op.sensor_index];
			else
				ctx = NULL;

			/* Handle slave address logic: if slave_addr is -1 (0xFFFF), use sensor's default */
			if (ctx != NULL && op.slave_addr == 0xFFFF) {
				op.slave_addr = ctx->subctx.i2c_write_id;
				SENSOR_CONSOLE_LOG_MSG("Using sensor default slave address: 0x%04x\n", op.slave_addr);
			}

			if (ctx != NULL) {
				mutex_lock(&ctx->mutex);
				if (ctx->is_streaming) {
					mutex_lock(&ctx->subctx.i2c_buffer_lock);
					if (op.reg_operation == 'r') {
						ret = _sensor_console_handle_read(ctx,
							&op, result_buf, sizeof(result_buf));
					} else if (op.reg_operation == 'w') {
						ret = _sensor_console_handle_write(ctx,
							&op, result_buf, sizeof(result_buf));
					} else if (op.reg_operation == 'x') {
						ret = _sensor_console_handle_write_read(ctx,
							&op, result_buf, sizeof(result_buf));
					} else {
						ret_snprintf = snprintf(result_buf, sizeof(result_buf),
							"ERROR: Invalid register operation: %c", op.reg_operation);
						SENSOR_CONSOLE_LOG_ERR("Invalid reg operation: %c\n", op.reg_operation);
					}
					if (ret_snprintf < 0 || ret_snprintf >= sizeof(result_buf))
						SENSOR_CONSOLE_LOG_ERR("snprintf failed for invalid reg opt error\n");
					mutex_unlock(&ctx->subctx.i2c_buffer_lock);
				} else {
					ret_snprintf = snprintf(result_buf, sizeof(result_buf),
							"ERROR: Sensor is not streaming");
					if (ret_snprintf < 0 || ret_snprintf >= sizeof(result_buf))
						SENSOR_CONSOLE_LOG_ERR("snprintf failed for not streaming error\n");
				}
				mutex_unlock(&ctx->mutex);
			} else {
				ret_snprintf = snprintf(result_buf, sizeof(result_buf),
						"ERROR: Invalid sensor (idx:%d) or not streaming",
						op.sensor_index);
				if (ret_snprintf < 0 || ret_snprintf >= sizeof(result_buf))
					SENSOR_CONSOLE_LOG_ERR("snprintf failed for invalid sensor error\n");

				SENSOR_CONSOLE_LOG_ERR("Invalid sensor (idx:%d) or not streaming\n", op.sensor_index);
			}
			mutex_unlock(&g_sensor_ctx.sensor_mutex);
		} else {
			ret_snprintf = snprintf(result_buf, sizeof(result_buf),
					"ERROR: Command parsing failed, ret:%d", ret);
			if (ret_snprintf < 0 || ret_snprintf >= sizeof(result_buf))
				SENSOR_CONSOLE_LOG_ERR("snprintf failed for command parsing error\n");
		}
	} else if (buf[0] >= '0' && buf[0] <= '9') {
		/* This is a numeric command */
		ret = kstrtouint(buf, 0, &cmd);
		if (ret != 0) {
			ret_snprintf = snprintf(result_buf, sizeof(result_buf),
					"ERROR: kstrtouint failed, input:%s, ret:%d", buf, ret);
			if (ret_snprintf < 0 || ret_snprintf >= sizeof(result_buf))
				SENSOR_CONSOLE_LOG_ERR("snprintf failed for kstrtouint error\n");

			SENSOR_CONSOLE_LOG_ERR("kstrtoint failed, input:%s, cmd:%u, ret:%d\n",
				buf, cmd, ret);
		} else {
			sensor_con_mgr_process_cmd(cmd, result_buf, sizeof(result_buf));
		}
	} else {
		ret_snprintf = snprintf(result_buf, sizeof(result_buf),
				"ERROR: Invalid command format: %s", buf);
		if (ret_snprintf < 0 || ret_snprintf >= sizeof(result_buf))
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for invalid command format error\n");

		SENSOR_CONSOLE_LOG_ERR("Invalid command format: %s\n", buf);
	}

store_result:
	/* Store the result */
	mutex_lock(&g_sensor_ctx.sensor_mutex);
	strncpy(g_sensor_ctx.cmd_history.last_result, result_buf, SENSOR_CONSOLE_RESULT_MAX_LEN - 1);
	g_sensor_ctx.cmd_history.last_result[SENSOR_CONSOLE_RESULT_MAX_LEN - 1] = '\0';
	mutex_unlock(&g_sensor_ctx.sensor_mutex);

	return count;
}

static int _sensor_console_handle_read(struct adaptor_ctx *ctx,
	struct sensor_register_op_cmd *op, char *result_buf, size_t buf_size)
{
	int ret;
	int ret_snprintf = 0;

	/* Execute read operation immediately */
	ret = sensor_read_register(ctx, op);
	if (ret < 0) {
		ret_snprintf = snprintf(result_buf, buf_size,
				"ERROR: Read failed - sensor:%d, addr:0x%04x, reg:0x%04x, ret:%d",
				op->sensor_index, op->slave_addr, op->reg_addr, ret);
		if (ret_snprintf < 0 || ret_snprintf >= buf_size)
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for read error\n");

		SENSOR_CONSOLE_LOG_ERR("sensor:%d read register:0x%04x fails\n",
			op->sensor_index, op->reg_addr);
	} else {
		ret_snprintf = snprintf(result_buf, buf_size,
				"SUCCESS: Read completed-sensor:%d, addr:0x%04x, reg:0x%04x, data:0x%04x",
				op->sensor_index,
				op->slave_addr,
				op->reg_addr,
				op->reg_data);
		if (ret_snprintf < 0 || ret_snprintf >= buf_size)
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for read success message\n");

		SENSOR_CONSOLE_LOG_MSG("sensor:%d r reg:0x%04x data:0x%04x success\n",
				op->sensor_index,
				op->reg_addr,
				op->reg_data);
	}
	return ret;
}

static int _sensor_console_handle_write(struct adaptor_ctx *ctx,
	struct sensor_register_op_cmd *op, char *result_buf, size_t buf_size)
{
	int ret;
	int ret_snprintf = 0;

	/* Execute write operation immediately */
	ret = sensor_write_register(ctx, op);
	if (ret < 0) {
		ret_snprintf = snprintf(result_buf, buf_size,
				"ERROR: Write failed - sensor:%d, addr:0x%04x, reg:0x%04x, data:0x%04x, ret:%d",
				op->sensor_index,
				op->slave_addr,
				op->reg_addr,
				op->reg_data,
				ret);
		if (ret_snprintf < 0 || ret_snprintf >= buf_size)
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for write error\n");

		SENSOR_CONSOLE_LOG_ERR("sensor:%d write register:0x%04x fails\n", op->sensor_index, op->reg_addr);
	} else {
		ret_snprintf = snprintf(result_buf, buf_size,
				"SUCCESS: Write completed-sensor:%d, addr:0x%04x, reg:0x%04x, data:0x%04x",
				op->sensor_index,
				op->slave_addr,
				op->reg_addr,
				op->reg_data);
		if (ret_snprintf < 0 || ret_snprintf >= buf_size)
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for write success message\n");

		SENSOR_CONSOLE_LOG_MSG("sensor:%d w reg:0x%04x data:0x%04x success\n",
				op->sensor_index,
				op->reg_addr,
				op->reg_data);
	}
	return ret;
}

static int _sensor_console_handle_write_read(struct adaptor_ctx *ctx,
	struct sensor_register_op_cmd *op, char *result_buf, size_t buf_size)
{
	int ret;
	int ret_snprintf = 0;
	struct sensor_register_op_cmd read_op;
	uint32_t written_data = op->reg_data;

	/* First, perform the write operation */
	ret = sensor_write_register(ctx, op);
	if (ret < 0) {
		ret_snprintf = snprintf(result_buf, buf_size,
			"ERROR: Write-Read failed at write - sensor:%d, addr:0x%04x, reg:0x%04x, data:0x%04x, ret:%d",
			op->sensor_index,
			op->slave_addr,
			op->reg_addr,
			op->reg_data,
			ret);
		if (ret_snprintf < 0 || ret_snprintf >= buf_size)
			SENSOR_CONSOLE_LOG_ERR("snprintf failed for write-read (write part) error\n");

		SENSOR_CONSOLE_LOG_ERR("sensor:%d write-read: w reg:0x%04x fails\n",
			op->sensor_index,
			op->reg_addr);
	} else {
		/* Write succeeded, now read back for verification */
		memcpy(&read_op, op, sizeof(struct sensor_register_op_cmd));
		read_op.reg_operation = 'r';
		read_op.reg_data = 0;/* Clear data field for read */

		ret = sensor_read_register(ctx, &read_op);
		if (ret < 0) {
			ret_snprintf = snprintf(result_buf, buf_size,
				"ERROR: Write-Read failed at read - sensor:%d, addr:0x%04x, reg:0x%04x, write_data:0x%04x, ret:%d",
				op->sensor_index,
				op->slave_addr,
				op->reg_addr,
				written_data,
				ret);
			if (ret_snprintf < 0 || ret_snprintf >= buf_size)
				SENSOR_CONSOLE_LOG_ERR("snprintf failed for W-R (read part) error\n");

			SENSOR_CONSOLE_LOG_ERR("sensor:%d write-read: read register:0x%04x fails\n",
				op->sensor_index, op->reg_addr);
		} else {
			/* Both operations succeeded, check if data matches */
			if (read_op.reg_data == written_data) {
				ret_snprintf = snprintf(result_buf, buf_size,
										"SUCCESS: W-R verified-sensor:%d, addr:0x%04x, reg:0x%04x, data:0x%04x",
										op->sensor_index,
										op->slave_addr,
										op->reg_addr,
										read_op.reg_data);
				if (ret_snprintf < 0 || ret_snprintf >= buf_size)
					SENSOR_CONSOLE_LOG_ERR("snprintf failed for W-R verified message\n");

				SENSOR_CONSOLE_LOG_MSG("sensor:%d W-R reg:0x%04x verified data:0x%04x\n",
										op->sensor_index,
										op->reg_addr,
										read_op.reg_data);
			} else {
				ret_snprintf = snprintf(result_buf, buf_size,
										"ERROR: W-R mismatch-sensor:%d, addr:0x%04x, reg:0x%04x, written:0x%04x, read:0x%04x",
										op->sensor_index,
										op->slave_addr,
										op->reg_addr,
										written_data,
										read_op.reg_data);
				if (ret_snprintf < 0 || ret_snprintf >= buf_size)
					SENSOR_CONSOLE_LOG_ERR("snprintf failed for W-R mismatch error\n");

				SENSOR_CONSOLE_LOG_ERR("sensor:%d W-R reg:0x%04x mismatch:written:0x%04x,read:0x%04x\n",
										op->sensor_index,
										op->reg_addr,
										written_data,
										read_op.reg_data);
			}
		}
	}
	return ret;
}

/* I2C register operations */
#ifdef CUST_I2C_SUPPORT
static int sensor_adaptor_ixc_read_register_cust(struct adaptor_ctx *ctx,
										struct sensor_register_op_cmd *op)
{
	int ret = 0, buf_count = 0;
	u8 buf[4];
	struct i3c_i2c_xfer msg[2];
	struct i3c_i2c_device *client = NULL;

	if (!ctx || !op)
		return -ENODEV;

	client = ctx->client;

	if (!client)
		return -ENODEV;

	if (client->protocol == I2C_PROTOCOL) {
		msg[0].addr = (op->slave_addr >> 1);
		msg[1].addr = (op->slave_addr >> 1);
	}

	if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_BYTE) {
		buf[buf_count++] = op->reg_addr & 0xFF;
	} else if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_WORD) {
		buf[buf_count++] = (op->reg_addr >> 8) & 0xFF;
		buf[buf_count++] = op->reg_addr & 0xFF;
	} else if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_QWORD) {
		buf[buf_count++] = (op->reg_addr >> 24) & 0xFF;
		buf[buf_count++] = (op->reg_addr >> 16) & 0xFF;
		buf[buf_count++] = (op->reg_addr >> 8) & 0xFF;
		buf[buf_count++] = op->reg_addr & 0xFF;
	} else {
		SENSOR_CONSOLE_LOG_ERR("invalid reg_addr_type (%d)\n", op->reg_addr_type);
		return -1;
	}

	msg[0].flags = 0;
	msg[0].buf = buf;
	msg[0].len = buf_count;

	msg[1].flags = 1;
	msg[1].buf = buf;
	msg[1].len = op->reg_data_type;

	ret = i3c_i2c_transfer(client, msg, 2);
	if (ret < 0) {
		SENSOR_CONSOLE_LOG_ERR("ixc transfer failed (%d)\n", ret);
		return ret;
	}

	if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_BYTE) {
		op->reg_data = buf[0];
	} else if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_WORD) {
		op->reg_data = ((u16)buf[0] << 8) | buf[1];
	} else if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_QWORD) {
		op->reg_data = ((u32)buf[0] << 24) | ((u32)buf[1] << 16) |
					((u32)buf[2] << 8) | buf[3];
	} else {
		SENSOR_CONSOLE_LOG_ERR("invalid reg_data_type (%d)\n", op->reg_data_type);
		return -1;
	}

	return 0;
}
#else
static int sensor_adaptor_ixc_read_register(struct adaptor_ctx *ctx,
										struct sensor_register_op_cmd *op)
{
	int ret = 0;
	u8 buf_u8 = 0;
	u16 buf_u16 = 0;

	if (!ctx || !op)
		return -ENODEV;

	if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_BYTE) {
		ret = adaptor_ixc_rd_u8(&ctx->subctx.ixc_client,
				ctx->subctx.i2c_write_id >> 1, op->reg_addr, &buf_u8);
	} else if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_WORD) {
		ret = adaptor_ixc_rd_u16(&ctx->subctx.ixc_client,
				ctx->subctx.i2c_write_id >> 1, op->reg_addr, &buf_u16);
	} else {
		SENSOR_CONSOLE_LOG_ERR("invalid reg_addr_type (%d)\n", op->reg_addr_type);
		return -1;
	}

	if(ret) {
		SENSOR_CONSOLE_LOG_ERR("ixc transfer failed (%d)\n", ret);
		return ret;
	}

	if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_BYTE) {
		op->reg_data = buf_u8;
	} else if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_WORD) {
		op->reg_data = buf_u16;
	} else {
		SENSOR_CONSOLE_LOG_ERR("invalid reg_data_type (%d)\n", op->reg_data_type);
		return -1;
	}

	return 0;
}
#endif /* CUST_I2C_SUPPORT */

#ifdef CUST_I2C_SUPPORT
static int sensor_adaptor_ixc_write_register_cust(struct adaptor_ctx *ctx,
										struct sensor_register_op_cmd *op)
{
	int ret = 0, buf_count = 0;
	u8 buf[8];
	struct i3c_i2c_xfer msg;
	struct i3c_i2c_device *client = NULL;

	if (!ctx || !op)
		return -ENODEV;

	client = ctx->client;

	if (!client)
		return -ENODEV;

	if (client->protocol == I2C_PROTOCOL)
		msg.addr = (op->slave_addr >> 1);

	if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_BYTE) {
		buf[buf_count++] = op->reg_addr & 0xFF;
	} else if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_WORD) {
		buf[buf_count++] = (op->reg_addr >> 8) & 0xFF;
		buf[buf_count++] = op->reg_addr & 0xFF;
	} else if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_QWORD) {
		buf[buf_count++] = (op->reg_addr >> 24) & 0xFF;
		buf[buf_count++] = (op->reg_addr >> 16) & 0xFF;
		buf[buf_count++] = (op->reg_addr >> 8) & 0xFF;
		buf[buf_count++] = op->reg_addr & 0xFF;
	} else {
		SENSOR_CONSOLE_LOG_ERR("invalid reg_addr_type (%d)\n", op->reg_addr_type);
		return -1;
	}

	if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_BYTE) {
		buf[buf_count++] = op->reg_data & 0xFF;
	} else if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_WORD) {
		buf[buf_count++] = (op->reg_data >> 8) & 0xFF;
		buf[buf_count++] = op->reg_data & 0xFF;
	} else if (op->reg_data_type == ADAPTOR_SENSOR_REG_TYPE_QWORD) {
		buf[buf_count++] = (op->reg_data >> 24) & 0xFF;
		buf[buf_count++] = (op->reg_data >> 16) & 0xFF;
		buf[buf_count++] = (op->reg_data >> 8) & 0xFF;
		buf[buf_count++] = op->reg_data & 0xFF;
	} else {
		SENSOR_CONSOLE_LOG_ERR("invalid reg_data_type (%d)\n", op->reg_data_type);
		return -1;
	}

	msg.flags = 0;
	msg.buf = buf;
	msg.len = buf_count;

	ret = i3c_i2c_transfer(client, &msg, 1);
	if (ret < 0) {
		SENSOR_CONSOLE_LOG_ERR("ixc transfer failed (%d)\n", ret);
		return ret;
	}

	return 0;
}
#else
static int sensor_adaptor_ixc_write_register(struct adaptor_ctx *ctx,
										struct sensor_register_op_cmd *op)
{
	int ret = 0;

	if (!ctx || !op)
		return -ENODEV;

	if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_BYTE) {
		ret = adaptor_ixc_wr_u8(&ctx->subctx.ixc_client,
				ctx->subctx.i2c_write_id >> 1, op->reg_addr, op->reg_data);
	} else if (op->reg_addr_type == ADAPTOR_SENSOR_REG_TYPE_WORD) {
		ret = adaptor_ixc_wr_u16(&ctx->subctx.ixc_client,
				ctx->subctx.i2c_write_id >> 1, op->reg_addr, op->reg_data);
	} else {
		SENSOR_CONSOLE_LOG_ERR("invalid reg_addr_type (%d)\n", op->reg_addr_type);
		return -1;
	}

	return 0;
}
#endif /* CUST_I2C_SUPPORT */

static int sensor_read_register(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op)
{
	int rc = -1;

	if (!ctx || !op)
		return rc;

	if (ctx->ixc_client.protocol == I2C_PROTOCOL) {
#ifdef CUST_I2C_SUPPORT
		rc = sensor_adaptor_ixc_read_register_cust(ctx, op);
#else
		rc = sensor_adaptor_ixc_read_register(ctx, op);
#endif

		if (rc < 0)
			SENSOR_CONSOLE_LOG_ERR("register:0x%04x I2C communication failed\n", op->reg_addr);
		else if (sensor_console_log_ctrl)
			SENSOR_CONSOLE_LOG_MSG("register:0x%04x read success! data = 0x%04x\n",
								op->reg_addr, op->reg_data);
	}

	return rc;
}

static int sensor_write_register(struct adaptor_ctx *ctx, struct sensor_register_op_cmd *op)
{
	int rc = -1;

	if (!ctx || !op)
		return rc;

	if (ctx->ixc_client.protocol == I2C_PROTOCOL) {
#ifdef CUST_I2C_SUPPORT
		rc = sensor_adaptor_ixc_write_register_cust(ctx, op);
#else
		rc = sensor_adaptor_ixc_write_register(ctx, op);
#endif

		if (rc < 0)
			SENSOR_CONSOLE_LOG_ERR("register: %04x I2C communication failed\n", op->reg_addr);
		else if (sensor_console_log_ctrl)
			SENSOR_CONSOLE_LOG_MSG("register:0x%04x write success! data = 0x%04x\n",
								op->reg_addr, op->reg_data);
	}

	return rc;
}

/* Command parsing function */
static int sensor_validate_and_parse_cmd(const char *cmd,
									struct sensor_register_op_cmd *op)
{
	int rc = -EINVAL; /* Initialize rc to a failure value */
	uint8_t sensor_index;
	uint16_t slave_addr, reg_addr, reg_data;
	uint8_t operation, reg_addr_type, reg_data_type;
	unsigned int temp_val;
	char *cmd_copy, *token, *s;
	char op_str[4] = {0};
	size_t cmd_len;

	SENSOR_CONSOLE_LOG_MSG("%s\n", cmd);

	if (op == NULL) {
		SENSOR_CONSOLE_LOG_ERR("op is NULL\n");
		return -EINVAL;
	}

	cmd_len = strlen(cmd);
	cmd_copy = kstrndup(cmd, cmd_len, GFP_KERNEL);
	if (!cmd_copy) {
		SENSOR_CONSOLE_LOG_ERR("Failed to allocate command copy\n");
		return -ENOMEM;
	}
	s = cmd_copy;

	/* 1. Parse sensor_index */
	token = strsep(&s, ",");
	if (!token || kstrtouint(token, 10, &temp_val)) {
		SENSOR_CONSOLE_LOG_ERR("Failed to parse sensor_index\n");
		goto parse_fail;
	}
	sensor_index = (uint8_t)temp_val;

	/* 2. Parse slave_addr */
	token = strsep(&s, ",");
	if (!token || kstrtouint(token, 16, &temp_val)) {
		SENSOR_CONSOLE_LOG_ERR("Failed to parse slave_addr\n");
		goto parse_fail;
	}
	slave_addr = (uint16_t)temp_val;

	/* 3. Parse operation string */
	token = strsep(&s, ",");
	if (!token || strncpy(op_str, token, sizeof(op_str) - 1) == NULL) {
		SENSOR_CONSOLE_LOG_ERR("Failed to parse operation string\n");
		goto parse_fail;
	}
	op_str[sizeof(op_str) - 1] = '\0'; /* Ensure null termination */

	/* 4. Parse reg_addr */
	token = strsep(&s, ",");
	if (!token || kstrtouint(token, 16, &temp_val)) {
		SENSOR_CONSOLE_LOG_ERR("Failed to parse reg_addr\n");
		goto parse_fail;
	}
	reg_addr = (uint16_t)temp_val;

	/* 5. Parse reg_data */
	token = strsep(&s, ",");
	if (!token || kstrtouint(token, 16, &temp_val)) {
		SENSOR_CONSOLE_LOG_ERR("Failed to parse reg_data\n");
		goto parse_fail;
	}
	reg_data = (uint16_t)temp_val;

	/* 6. Parse reg_addr_type */
	token = strsep(&s, ",");
	if (!token || kstrtouint(token, 10, &temp_val)) {
		SENSOR_CONSOLE_LOG_ERR("Failed to parse reg_addr_type\n");
		goto parse_fail;
	}
	reg_addr_type = (uint8_t)temp_val;

	/* 7. Parse reg_data_type */
	token = strsep(&s, ",");
	if (!token || kstrtouint(token, 10, &temp_val)) {
		SENSOR_CONSOLE_LOG_ERR("Failed to parse reg_data_type\n");
		goto parse_fail;
	}
	reg_data_type = (uint8_t)temp_val;

	/* Check for any remaining tokens (too many arguments) */
	if (s != NULL) {
		SENSOR_CONSOLE_LOG_ERR("Too many arguments in command: %s\n", cmd);
		goto parse_fail;
	}

	/* Validate and assign parsed values */
	if (sensor_index >= MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM) {
		SENSOR_CONSOLE_LOG_ERR("Invalid sensor index: %d (max %d)\n",
			sensor_index, MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM - 1);
		goto parse_fail;
	}

	if (strcmp(op_str, "w--") == 0) {
		operation = 'w';
	} else if (strcmp(op_str, "r--") == 0) {
		operation = 'r';
	} else if (strcmp(op_str, "wr-") == 0) {
		operation = 'x'; /* Use 'x' internally for write-read operation */
	} else {
		SENSOR_CONSOLE_LOG_ERR("Invalid operation: %s\n", op_str);
		goto parse_fail;
	}

	if (reg_addr_type != ADAPTOR_SENSOR_REG_TYPE_BYTE &&
		reg_addr_type != ADAPTOR_SENSOR_REG_TYPE_WORD &&
		reg_addr_type != ADAPTOR_SENSOR_REG_TYPE_QWORD) {
		SENSOR_CONSOLE_LOG_ERR("Invalid reg_addr_type: %d\n", reg_addr_type);
		goto parse_fail;
	}

	if (reg_data_type != ADAPTOR_SENSOR_REG_TYPE_BYTE &&
		reg_data_type != ADAPTOR_SENSOR_REG_TYPE_WORD &&
		reg_data_type != ADAPTOR_SENSOR_REG_TYPE_QWORD) {
		SENSOR_CONSOLE_LOG_ERR("Invalid reg_data_type: %d\n", reg_data_type);
		goto parse_fail;
	}

	op->sensor_index = sensor_index;
	op->slave_addr = slave_addr;
	op->reg_operation = operation;
	op->reg_addr = reg_addr;
	op->reg_data = reg_data;
	op->reg_addr_type = reg_addr_type;
	op->reg_data_type = reg_data_type;

	SENSOR_CONSOLE_LOG_MSG("sensor_index = %d, slave_addr = 0x%04x, reg_operation = %c\n",
		op->sensor_index, op->slave_addr, op->reg_operation);
	SENSOR_CONSOLE_LOG_MSG("reg_addr = 0x%04x, reg_data = 0x%04x, reg_addr_type = %d, reg_data_type = %d\n",
		op->reg_addr, op->reg_data, op->reg_addr_type, op->reg_data_type);

	rc = 0; /* Success */

parse_fail:
	kfree(cmd_copy);
	return rc;
}


/* Public functions */
int adaptor_core_sensor_console_init(void)
{
	if (g_sensor_ctx.is_initialized) {
		SENSOR_CONSOLE_LOG_MSG("Already initialized\n");
		return 0;
	}

	memset(&g_sensor_ctx, 0, sizeof(struct adaptor_core_global_sensor_ctx));
	mutex_init(&g_sensor_ctx.sensor_mutex);

	/* Initialize command history */
	memset(&g_sensor_ctx.cmd_history, 0, sizeof(struct sensor_console_cmd_history));
	g_sensor_ctx.cmd_history.timestamp_ns = ktime_get_ns();

	sensor_con_mgr_st_init();

	g_sensor_ctx.is_initialized = 1;
	SENSOR_CONSOLE_LOG_MSG("Initialized successfully\n");

	return 0;
}

void adaptor_core_sensor_console_exit(void)
{
	if (!g_sensor_ctx.is_initialized)
		return;
	g_sensor_ctx.is_initialized = 0;
}

int adaptor_core_sensor_console_create_device_file(struct device *dev)
{
	int ret;

	if (!dev || !g_sensor_ctx.is_initialized)
		return -EINVAL;

	ret = device_create_file(dev, &dev_attr_sensor_console);
	if (ret)
		SENSOR_CONSOLE_LOG_ERR("Failed to create sysfs sensor_console file, ret=%d\n", ret);

	return ret;
}

void adaptor_core_sensor_console_remove_device_file(struct device *dev)
{
	if (!dev || !g_sensor_ctx.is_initialized)
		return;

	device_remove_file(dev, &dev_attr_sensor_console);
}

int adaptor_core_sensor_console_register_ctx(struct adaptor_ctx *ctx)
{
	int i;

	if (!ctx || !g_sensor_ctx.is_initialized)
		return -EINVAL;

	mutex_lock(&g_sensor_ctx.sensor_mutex);

	/* Find an empty slot */
	for (i = 0; i < MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM; i++) {
		if (g_sensor_ctx.adaptor_ctxs[i] == NULL) {
			g_sensor_ctx.adaptor_ctxs[i] = ctx;
			SENSOR_CONSOLE_LOG_MSG("Registered sensor %s at index %d ctx->subdrv->id %d\n",
								ctx->sd.name, i, ctx->subdrv->id);
			mutex_unlock(&g_sensor_ctx.sensor_mutex);
			return 0;
		}
	}

	mutex_unlock(&g_sensor_ctx.sensor_mutex);
	SENSOR_CONSOLE_LOG_ERR("No free slot to register sensor %s\n", ctx->sd.name);

	return -ENOSPC;
}

void adaptor_core_sensor_console_unregister_ctx(struct adaptor_ctx *ctx)
{
	int i;

	if (!ctx || !g_sensor_ctx.is_initialized)
		return;

	mutex_lock(&g_sensor_ctx.sensor_mutex);

	for (i = 0; i < MAX_ADAPTOR_CORE_SUPPORT_SENSOR_NUM; i++) {
		if (g_sensor_ctx.adaptor_ctxs[i] == ctx) {
			SENSOR_CONSOLE_LOG_MSG("Unregistered sensor %s from index %d\n",
								ctx->sd.name, i);
			g_sensor_ctx.adaptor_ctxs[i] = NULL;
			break;
		}
	}

	mutex_unlock(&g_sensor_ctx.sensor_mutex);
}
