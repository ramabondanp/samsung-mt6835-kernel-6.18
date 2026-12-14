// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/mutex.h>
#include <linux/types.h>
#include <linux/string.h>
#include <linux/errno.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/uaccess.h>
#include <linux/device.h>
#include <linux/ktime.h>

#include "conn_tasar.h"

unsigned int gTasarDbgLvl = CONN_TASAR_LOG_INFO_LVL;

static DEFINE_MUTEX(conn_tasar_mutex);

/* Char device globals */
#define CONN_TASAR_DEV_NAME       "conn_tasar_dev"
static int conn_tasar_major;
static struct cdev conn_tasar_cdev;
static struct class *conn_tasar_class;
static struct device *conn_tasar_device;

/* Per-driver callback for update notification (NULL if not registered) */
static conn_tasar_cb_t conn_tasar_update_cb[CONN_TASAR_DRV_MAX] = {NULL};
/* Track if device node created */
static bool conn_tasar_dev_node_created;

/* Global persistent info */
static struct conn_tasar_info g_conn_tasar_info;
/* Host write status tracker */
static enum conn_tasar_host_write_status g_host_write_status = CONN_TASAR_HOST_WRITE_NONE;


/* Internal: Notify user space (uevent); stub if not implemented */
static int conn_notify_host_update_file(void);


/* Initialize g_conn_tasar_info: Every field all bits set to 0
 * Exception:
 *   - *_invalid_flag fields set to 1
 */
static void conn_tasar_info_init(void)
{
	/* Set all bits to 0 */
	memset(&g_conn_tasar_info, 0x00, sizeof(g_conn_tasar_info));

	/* magic string for checking */
	g_conn_tasar_info.magic = CONN_TASAR_MAGIC;

	/* md_ccci_info invalid_flag */
	g_conn_tasar_info.md_ccci_info.md_info_invalid_flag = 1;

	/* fw_tasar_info: invalid_flag */
	g_conn_tasar_info.fw_tasar_info.conn_info_invalid_flag = 1;
}

/* Notify registered driver callback for given reason/scenario. */
static void conn_tasar_notify_one_driver_cb(int reason)
{
	int i, ret = 0;

	for (i = 0; i < CONN_TASAR_DRV_MAX; ++i) {
		if (conn_tasar_update_cb[i] != NULL) {
			ret = conn_tasar_update_cb[i](reason);
			if (ret < 0) {
				CONN_TASAR_LOG_INFO("drv[%d] reason[%d] failed, next\n", i, reason);
				continue;
			}
			break;
		}
	}
}

/* Get/Set operation for firmware tasar info of each driver type */
int conn_tasar_fw_info_op(enum conn_tasar_op op, enum conn_tasar_drv drv, struct conn_tasar_fw_info *pinfo)
{
	int ret = 0;

	if (!pinfo) {
		CONN_TASAR_LOG_ERR("pinfo is NULL\n");
		return -EINVAL;
	}
	if (drv < 0 || drv >= CONN_TASAR_DRV_MAX) {
		CONN_TASAR_LOG_ERR("drv out of range [%d]\n", drv);
		return -EINVAL;
	}

	mutex_lock(&conn_tasar_mutex);
	if (op == CONN_TASAR_OP_GET) {
		/* calculate delta_t_latest_conn_off */
		if (!g_conn_tasar_info.fw_tasar_info.conn_info_invalid_flag) {
			/* valid case, use last off time */

			/* safety check, not supposed to happened */
			if (ktime_get_real_ns() < g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time)
				CONN_TASAR_LOG_ERR("current_epoch[%llu], conn_off_epoch_time[%llu]\n",
					ktime_get_real_ns(), g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time);
			/* calculate delta off time */
			g_conn_tasar_info.fw_tasar_info.delta_t_latest_conn_off =
			ktime_get_real_ns() / NSEC_PER_MSEC - g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time;
			/* safety check, not supposed to happened */
			if (g_conn_tasar_info.fw_tasar_info.delta_t_latest_conn_off > 0xFFFFFFFF)
				CONN_TASAR_LOG_ERR("delta_t_latest_conn_off[%llu] > 0xFFFFFFFF\n",
						g_conn_tasar_info.fw_tasar_info.delta_t_latest_conn_off);
		} else {
			/* invalid case, if first connsys on after boot, use current kernel time */
			if (!g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time)
				g_conn_tasar_info.fw_tasar_info.delta_t_latest_conn_off =
					ktime_get_boottime_ns() / NSEC_PER_MSEC;
			else
				g_conn_tasar_info.fw_tasar_info.delta_t_latest_conn_off = 0;
		}

		/* calculate conn_used_scf */
		g_conn_tasar_info.fw_tasar_info.conn_used_scf =
			g_conn_tasar_info.fw_tasar_info.bt_used_scf + g_conn_tasar_info.fw_tasar_info.wifi_used_scf;

		/* update to driver local var */
		memcpy(pinfo, &g_conn_tasar_info.fw_tasar_info, sizeof(struct conn_tasar_fw_info));
		CONN_TASAR_LOG_INFO("CONN_TASAR_OP_GET drv[%d] invalid[%d], conn_off_tm[%llu], delta_t_off[%llu]\n",
				drv, g_conn_tasar_info.fw_tasar_info.conn_info_invalid_flag,
				g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time,
				g_conn_tasar_info.fw_tasar_info.delta_t_latest_conn_off);
	} else if (op == CONN_TASAR_OP_SET) {
		/* Update fw info for specified driver, may notify user-space */
		memcpy(&g_conn_tasar_info.fw_tasar_info, pinfo, sizeof(struct conn_tasar_fw_info));
		g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time = ktime_get_real_ns() / NSEC_PER_MSEC;
		conn_notify_host_update_file();
		CONN_TASAR_LOG_INFO("CONN_TASAR_OP_SET drv[%d] invalid[%d], conn_off_epoch_time[%llu]\n",
				drv, g_conn_tasar_info.fw_tasar_info.conn_info_invalid_flag,
				g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time);
	} else {
		CONN_TASAR_LOG_ERR("invalid op[%d]\n", op);
		ret = -EINVAL;
	}
	mutex_unlock(&conn_tasar_mutex);

	return ret;
}
EXPORT_SYMBOL(conn_tasar_fw_info_op);

/* Get/Set operation for Modem CCCI info */
int conn_tasar_md_info_op(enum conn_tasar_op op, enum conn_tasar_drv drv, struct conn_tasar_md_ccci_info *pinfo)
{
	int ret = 0;

	if (!pinfo) {
		CONN_TASAR_LOG_ERR("pinfo is NULL\n");
		return -EINVAL;
	}

	mutex_lock(&conn_tasar_mutex);
	if (op == CONN_TASAR_OP_GET) {
		/* update delta time */
		/* calculate delta_t_latest_conn_off */
		if (!g_conn_tasar_info.md_ccci_info.md_info_invalid_flag) {
			/* valid case */

			/* safety check, not supposed to happened */
			if (ktime_get_real_ns() < g_conn_tasar_info.md_ccci_info.md_off_epoch_time)
				CONN_TASAR_LOG_INFO("current_epoch[%llu], md_off_epoch[%llu]\n",
						ktime_get_real_ns(), g_conn_tasar_info.md_ccci_info.md_off_epoch_time);
			/* calcalate delta md off time */
			g_conn_tasar_info.md_ccci_info.delta_t_md_off =
				ktime_get_real_ns() / NSEC_PER_MSEC - g_conn_tasar_info.md_ccci_info.md_off_epoch_time;
			/* safety check, not supposed to happened */
			if (g_conn_tasar_info.md_ccci_info.delta_t_md_off > 0xFFFFFFFF)
				CONN_TASAR_LOG_INFO("delta_t_md_off[%llu] > 0xFFFFFFFF\n",
						g_conn_tasar_info.md_ccci_info.delta_t_md_off);
		} else {
			/* invalid case */
			g_conn_tasar_info.md_ccci_info.delta_t_md_off = ktime_get_boottime_ns() / NSEC_PER_MSEC;
		}
		CONN_TASAR_LOG_INFO(
			"CONN_TASAR_OP_GET drv[%d], invalid_flag[%d], md_off_epoch[%llu], delta_md_off[%llu]\n",
			drv, g_conn_tasar_info.md_ccci_info.md_info_invalid_flag,
			g_conn_tasar_info.md_ccci_info.md_off_epoch_time,
			g_conn_tasar_info.md_ccci_info.delta_t_md_off);
		memcpy(pinfo, &g_conn_tasar_info.md_ccci_info, sizeof(struct conn_tasar_md_ccci_info));
	} else if (op == CONN_TASAR_OP_SET) {
		if (pinfo->md_msg == CONN_TASAR_CCCI_MSG_ON_OFF) {
			g_conn_tasar_info.md_ccci_info.md_info_invalid_flag = pinfo->md_info_invalid_flag;
			g_conn_tasar_info.md_ccci_info.md_status = pinfo->md_status;
			if (!g_conn_tasar_info.md_ccci_info.md_info_invalid_flag) {
				/* valid case, update value */
				g_conn_tasar_info.md_ccci_info.md_used_scf = pinfo->md_used_scf;
				g_conn_tasar_info.md_ccci_info.md_time_win = pinfo->md_time_win;
				/* if md off, update off time */
				if (!g_conn_tasar_info.md_ccci_info.md_status)
					g_conn_tasar_info.md_ccci_info.md_off_epoch_time =
						ktime_get_real_ns() / NSEC_PER_MSEC;
			} else {
				/* invalid case, not supposed to happen in on/off msg */
				CONN_TASAR_LOG_INFO("md_info_invalid_flag in CCCI_MSG_ON_OFF\n");
				g_conn_tasar_info.md_ccci_info.md_used_scf = 0;
				g_conn_tasar_info.md_ccci_info.md_time_win = 0;
				/* if md off, update off time */
				if (!g_conn_tasar_info.md_ccci_info.md_status)
					g_conn_tasar_info.md_ccci_info.md_off_epoch_time = 0;
			}
		} else if (pinfo->md_msg == CONN_TASAR_CCCI_MSG_BOOT) {
			g_conn_tasar_info.md_ccci_info.md_info_invalid_flag = pinfo->md_info_invalid_flag;
			if (!g_conn_tasar_info.md_ccci_info.md_info_invalid_flag) {
				/* valid case, update value */
				g_conn_tasar_info.md_ccci_info.md_used_scf = pinfo->md_used_scf;
				g_conn_tasar_info.md_ccci_info.md_off_epoch_time = pinfo->md_off_epoch_time;
			} else {
				/* invalid case */
				g_conn_tasar_info.md_ccci_info.md_used_scf = 0;
				g_conn_tasar_info.md_ccci_info.md_off_epoch_time = 0;
			}
		} else {
			CONN_TASAR_LOG_WARN("not support ccci msg[%d]\n", pinfo->md_msg);
			ret = -EINVAL;
		}
		CONN_TASAR_LOG_INFO(
			"CONN_TASAR_OP_SET drv[%d], md_msg[%d], md_status[%d], invalid_flag[%d], off_time[%llu]\n",
			drv, pinfo->md_msg, g_conn_tasar_info.md_ccci_info.md_status,
			g_conn_tasar_info.md_ccci_info.md_info_invalid_flag,
			g_conn_tasar_info.md_ccci_info.md_off_epoch_time);
	} else {
		CONN_TASAR_LOG_ERR("invalid op[%d]\n", op);
		ret = -EINVAL;
	}
	mutex_unlock(&conn_tasar_mutex);

	return ret;
}
EXPORT_SYMBOL(conn_tasar_md_info_op);

/* API for driver to check host write status
 * Returns: 0 = not written; 1 = write OK; 2 = write fail
 */
int conn_tasar_host_write_status(void)
{
	return g_host_write_status;
}
EXPORT_SYMBOL(conn_tasar_host_write_status);

/*
 * Copy current g_conn_tasar_info to user-provided buffer in user space.
 * Used by: dev_read(), ioctl GET_CACHE_STATS, ioctl GET_LATEST_STATS
 * Arguments:
 *   - user_ptr: user space pointer to struct conn_tasar_info (__user)
 * Return:
 *   - sizeof(struct conn_tasar_info) on success
 *   - <0 on error: -EFAULT/-EINVAL
 */
static ssize_t conn_tasar_info_copy_to_user(char __user *user_ptr)
{
	ssize_t ret = 0;

	if (!user_ptr) {
		CONN_TASAR_LOG_ERR("Error: NULL user pointer\n");
		return -EINVAL;
	}

	mutex_lock(&conn_tasar_mutex);
	if (copy_to_user(user_ptr, &g_conn_tasar_info, sizeof(struct conn_tasar_info))) {
		CONN_TASAR_LOG_ERR("Error: copy_to_user failed\n");
		ret = -EFAULT;
	} else {
		ret = sizeof(struct conn_tasar_info);
		CONN_TASAR_LOG_INFO("g_conn_tasar_info copy_to_user OK\n");
	}
	mutex_unlock(&conn_tasar_mutex);

	return ret;
}

/*
 * Handler for CONN_TASAR_IOC_GET_CACHE_STATS
 * Purpose: Copy current cache stats to user-provided buffer.
 *   - arg: user space pointer to struct conn_tasar_info
 * Return: sizeof(struct conn_tasar_info) on success, <0 on error
 */
static int conn_tasar_ioc_get_cache_stats_hdlr(unsigned long arg)
{
	ssize_t ret = 0;
	char __user *user_ptr = (char __user *)arg;

	if (!user_ptr) {
		CONN_TASAR_LOG_ERR("Error: NULL user pointer\n");
		return -EINVAL;
	}

	/* Use shared utility API for copy logic */
	ret = conn_tasar_info_copy_to_user(user_ptr);
	return ret;
}

/*
 * Handler for CONN_TASAR_IOC_GET_LATEST_STATS
 * Purpose: Copy current cache stats to user-provided buffer.
 *   - arg: user space pointer to struct conn_tasar_info
 * Return: sizeof(struct conn_tasar_info) on success, <0 on error
 */
static int conn_tasar_ioc_get_latest_stats_hdlr(unsigned long arg)
{
	ssize_t ret = 0;
	char __user *user_ptr = (char __user *)arg;

	if (!user_ptr) {
		CONN_TASAR_LOG_ERR("Error: NULL user pointer\n");
		return -EINVAL;
	}

	/* Use shared utility API for copy logic */
	conn_tasar_notify_one_driver_cb(CONN_CB_GET_SHUTDOWN_INFO);
	ret = conn_tasar_info_copy_to_user(user_ptr);

	return ret;
}

static long conn_tasar_dev_unlocked_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	int err = 0;

	switch (cmd) {
	case CONN_TASAR_IOC_GET_CACHE_STATS:
		err = conn_tasar_ioc_get_cache_stats_hdlr(arg);
		break;
	case CONN_TASAR_IOC_GET_LATEST_STATS:
		err = conn_tasar_ioc_get_latest_stats_hdlr(arg);
		break;
	default:
		CONN_TASAR_LOG_ERR("Unsupported ioctl cmd 0x%x", cmd);
		err = -EOPNOTSUPP;
		break;
	};

	return err;
}
#if IS_ENABLED(CONFIG_COMPAT)
static long conn_tasar_dev_compat_ioctl(struct file *filp, unsigned int cmd, unsigned long arg)
{
	return conn_tasar_dev_unlocked_ioctl(filp, cmd, arg);
}
#endif

/* Read from /dev/conn_tasar_dev: copy current g_conn_tasar_info to user space
 * user buffer size must exactly match struct conn_tasar_info
 */
static ssize_t conn_tasar_dev_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
	ssize_t ret = 0;

	if (count < sizeof(struct conn_tasar_info)) {
		CONN_TASAR_LOG_ERR("Error: invalid read size (%zu)\n", count);
		return -EINVAL;
	}

	/* Prevent reading multiple times in one open (optional) */
	if (*ppos != 0)
		return 0;

	ret = conn_tasar_info_copy_to_user(buf);
	if (ret > 0)
		*ppos += ret;

	return ret;
}

/* Write to /dev/conn_tasar_dev: Update g_conn_tasar_info via user-space raw data
 * Raw data length must be equal to struct conn_tasar_info
 * Strict check to prevent overflow or fuzzy penetration
 * On successful write, notify only the first registered driver update callback.
 */
static ssize_t conn_tasar_dev_write(struct file *file, const char __user *buf,
									 size_t count, loff_t *ppos)
{
	struct conn_tasar_info temp_info = {0};

	CONN_TASAR_LOG_INFO("write called, count: %zu\n", count);

	/* Strict size check, reject abnormal data */
	if (count != sizeof(struct conn_tasar_info)) {
		CONN_TASAR_LOG_ERR("invalid write size (%zu)\n", count);
		g_host_write_status = CONN_TASAR_HOST_WRITE_FAIL;
		return -EINVAL;
	}
	/* Use temp struct for copy_from_user to avoid overwriting g_conn_tasar_info */
	if (copy_from_user(&temp_info, buf, sizeof(struct conn_tasar_info))) {
		CONN_TASAR_LOG_ERR("copy_from_user failed\n");
		g_host_write_status = CONN_TASAR_HOST_WRITE_FAIL;
		return -EFAULT;
	}

	/* Validate magic value for structure integrity */
	if (temp_info.magic != CONN_TASAR_MAGIC) {
		CONN_TASAR_LOG_ERR("magic check failed (got 0x%x)\n", temp_info.magic);
		g_host_write_status = CONN_TASAR_HOST_WRITE_FAIL;
		return -EINVAL;
	}

	mutex_lock(&conn_tasar_mutex);
	/* update file info to struct, only fw info */
	memcpy(&g_conn_tasar_info.fw_tasar_info, &temp_info.fw_tasar_info, sizeof(g_conn_tasar_info.fw_tasar_info));

	/* Record the boot time(ms) to determine whether the invalid state is due to
	 * the first connsys power-on or a failed previous power-off.
	 */
	if (g_conn_tasar_info.fw_tasar_info.conn_info_invalid_flag)
		g_conn_tasar_info.fw_tasar_info.conn_off_epoch_time = 0;

	mutex_unlock(&conn_tasar_mutex);

	/* Notify only the first registered driver update callback
	 * If multiple callbacks are registered, only the first (lowest enum) will be notified.
	 */
	conn_tasar_notify_one_driver_cb(CONN_CB_UPDATE_BOOT_INFO);

	g_host_write_status = CONN_TASAR_HOST_WRITE_OK;

	return sizeof(struct conn_tasar_info);
}

/* file_operations for /dev/conn_tasar_dev */
static const struct file_operations conn_tasar_fops = {
	.owner = THIS_MODULE,
	.write = conn_tasar_dev_write,
	.read = conn_tasar_dev_read,
	.unlocked_ioctl = conn_tasar_dev_unlocked_ioctl,
#if IS_ENABLED(CONFIG_COMPAT)
	.compat_ioctl = conn_tasar_dev_compat_ioctl,
#endif
};

/* Internal: Create device node if any driver callback registered */
static void conn_tasar_device_node_create_if_ready(void)
{
	dev_t dev;
	int ret;
	int has_cb = 0;
	int i;

	/* Already created? */
	if (conn_tasar_dev_node_created)
		return;

	/* Check if any callback is registered (non-NULL) */
	for (i = 0; i < CONN_TASAR_DRV_MAX; ++i) {
		if (conn_tasar_update_cb[i] != NULL) {
			has_cb = 1;
			break;
		}
	}
	if (!has_cb) {
		CONN_TASAR_LOG_ERR("there is no callback to notify\n");
		return;
	}

	dev = MKDEV(conn_tasar_major, 0);

	/* If not yet allocated major, do it */
	if (conn_tasar_major == 0) {
		ret = alloc_chrdev_region(&dev, 0, 1, CONN_TASAR_DEV_NAME);
		if (ret < 0) {
			CONN_TASAR_LOG_ERR("alloc_chrdev_region failed [%d]\n", ret);
			return;
		}
		conn_tasar_major = MAJOR(dev);
	}

	cdev_init(&conn_tasar_cdev, &conn_tasar_fops);
	conn_tasar_cdev.owner = THIS_MODULE;
	ret = cdev_add(&conn_tasar_cdev, dev, 1);
	if (ret) {
		CONN_TASAR_LOG_ERR("cdev_add failed [%d]\n", ret);
		return;
	}
	conn_tasar_class = class_create(CONN_TASAR_DEV_NAME);
	if (IS_ERR(conn_tasar_class)) {
		ret = PTR_ERR(conn_tasar_class);
		CONN_TASAR_LOG_ERR("class_create failed [%d]\n", ret);
		cdev_del(&conn_tasar_cdev);
		return;
	}
	conn_tasar_device = device_create(conn_tasar_class, NULL, dev, NULL, CONN_TASAR_DEV_NAME);
	if (IS_ERR(conn_tasar_device)) {
		ret = PTR_ERR(conn_tasar_device);
		CONN_TASAR_LOG_ERR("device_create failed [%d]\n", ret);
		class_destroy(conn_tasar_class);
		cdev_del(&conn_tasar_cdev);
		return;
	}
	conn_tasar_dev_node_created = true;
	CONN_TASAR_LOG_INFO("Node /dev/%s created, major %d after any callback registered\n",
					CONN_TASAR_DEV_NAME, conn_tasar_major);
}


/* Module init: Only do struct/init, don't create device node */
int conn_tasar_init(void)
{
	CONN_TASAR_LOG_INFO("initialization called\n");

	/* Initialize global info struct */
	conn_tasar_info_init();

	conn_tasar_major = 0;           /* Will be assigned once node is created */
	conn_tasar_dev_node_created = false;

	/* Wait for both callbacks registered before creating dev node */
	return 0;
}


/* Module exit: Release char dev, class, node, and reset callbacks */
void conn_tasar_deinit(void)
{
	dev_t dev;
	int i;

	CONN_TASAR_LOG_INFO("deinitialization called, major(%d)\n", conn_tasar_major);

	if (conn_tasar_major != 0) {
		dev = MKDEV(conn_tasar_major, 0);
		if (conn_tasar_device)
			device_destroy(conn_tasar_class, dev);
		if (conn_tasar_class)
			class_destroy(conn_tasar_class);
		cdev_del(&conn_tasar_cdev);
		unregister_chrdev_region(dev, 1);
	}

	/* Reset all registered callback info */
	for (i = 0; i < CONN_TASAR_DRV_MAX; ++i)
		conn_tasar_update_cb[i] = NULL;

	conn_tasar_major = 0;
	conn_tasar_dev_node_created = false;

	CONN_TASAR_LOG_INFO("resources freed\n");
}

/* API for driver to register update notification callback */
int conn_tasar_register_callback(enum conn_tasar_drv drv, conn_tasar_cb_t cb)
{
	if (drv < 0 || drv >= CONN_TASAR_DRV_MAX) {
		CONN_TASAR_LOG_ERR("Invalid drv %d.\n", drv);
		return -EINVAL;
	}
	if (!cb) {
		CONN_TASAR_LOG_ERR("NULL callback for drv %d\n", drv);
		return -EINVAL;
	}

	mutex_lock(&conn_tasar_mutex);
	conn_tasar_update_cb[drv] = cb;
	CONN_TASAR_LOG_INFO("Callback registered for drv %d\n", drv);
	conn_tasar_device_node_create_if_ready(); /* Try creating dev node if ready */
	mutex_unlock(&conn_tasar_mutex);

	return 0;
}
EXPORT_SYMBOL(conn_tasar_register_callback);

/* Stub for uevent/user space notification */
static int conn_notify_host_update_file(void)
{
	int ret = 0;
	const char *envp[2] = { NULL, NULL };

	envp[0] = "CONN_TASAR:UPDATE_TO_FILE";
	ret = kobject_uevent_env(&conn_tasar_device->kobj, KOBJ_CHANGE, (char **)envp);
	CONN_TASAR_LOG_INFO("Uevent Send : CONN_TASAR:UPDATE_TO_FILE\n");

	return ret;
}

