// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <asm/io.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/interrupt.h>
#include <linux/kernel.h>
#include <linux/limits.h>
#include <linux/module.h>
#include <linux/mutex.h>
#include <linux/of.h>
#include <linux/of_address.h>
#include <linux/of_irq.h>
#include <linux/platform_device.h>
#include <linux/proc_fs.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/time.h>
#include <linux/types.h>
#include <linux/uaccess.h>
#include <linux/workqueue.h>

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
#include <linux/scmi_protocol.h>
#include <tinysys-scmi.h>
#endif

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SSPM_SUPPORT)
#include <sspm_reservedmem.h>
#endif

#include <apmcupm_scmi_v2.h>

#include "odpm_common.h"
#include "odpm_interface.h"

static char dbgbuf[4096] = {0};
#define log2buf(p, s, fmt, args...) \
	(p += scnprintf(p, sizeof(s) - strlen(s), fmt, ##args))
#undef log
#define log(fmt, args...)   log2buf(p, dbgbuf, fmt, ##args)
#define log_p(fmt, args...)   log2buf(*p, dbgbuf, fmt, ##args)

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
static struct scmi_tinysys_info_st *tinfo;
static int scmi_apmcupm_id;
struct apmcupm_scmi_set_input odpm_scmi_set_data;
#endif

static struct odpm_cfg cfg;
static struct proc_dir_entry *odpm_droot;

static unsigned int odpm_fs_enable;
static unsigned int odpm_fs_debug_mode;
static unsigned int odpm_fs_data_sync;

static DEFINE_MUTEX(odpm_event_mutex);
static DEFINE_MUTEX(odpm_cfg_data_mutex);
static DEFINE_MUTEX(odpm_data_sync_mutex);

static int odpm_send_event(unsigned int event,
			   struct scmi_tinysys_status *odpm_rvalue)
{
	int ret = ODPM_RET_SCMI_ERR;

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	mutex_lock(&odpm_event_mutex);
	unsigned int user_info =
				(APMCU_SET_UID(APMCU_SCMI_UID_ODPM) |
				APMCU_SET_UUID(APMCU_SCMI_UUID_ODPM) |
				APMCU_SET_MG);
	struct scmi_tinysys_status rvalue;

	if (odpm_rvalue == NULL)
		odpm_rvalue = &rvalue;

	if (!tinfo) {
		mutex_unlock(&odpm_event_mutex);
		return ret;
	}

	odpm_scmi_set_data.user_info =
			(user_info | APMCU_SET_ACT(event));

	/* SCMI GET interface return sspm sram address */
	ret = scmi_tinysys_common_get(tinfo->ph, scmi_apmcupm_id,
			odpm_scmi_set_data.user_info, odpm_rvalue);
	if (ret)
		cfg.evt_err |= (0x1 << event);
	else
		cfg.evt_err &= ~(0x1 << event);

	mutex_unlock(&odpm_event_mutex);
#endif
	return ret;
}

static int odpm_get_sspm_sram(bool init, bool recovery)
{
	int ret = 0;

#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	struct scmi_tinysys_status odpm_root_rvalue;
	struct scmi_tinysys_status odpm_buck_rvalue;
	struct scmi_tinysys_status odpm_rail_rvalue;

	mutex_lock(&odpm_cfg_data_mutex);
	if (init || (recovery && (cfg.err & ODPM_ACT_GET_SRAM))) {
		ret |= odpm_send_event(ODPM_ACT_GET_SRAM, &odpm_root_rvalue);
		if (((odpm_root_rvalue.r2 & ODPM_SCMI_MAGIC_NUMBER) ==
			ODPM_SCMI_MAGIC_NUMBER) && !ret) {
			cfg.root_data = (struct odpm_root_data *)
					sspm_sbuf_get(odpm_root_rvalue.r1);
		}
	}

	if (init || (recovery && (cfg.err & ODPM_ACT_GET_BUCK_SRAM))) {
		ret |= odpm_send_event(ODPM_ACT_GET_BUCK_SRAM,
				       &odpm_buck_rvalue);
		if (((odpm_buck_rvalue.r2 & ODPM_SCMI_MAGIC_NUMBER) ==
			ODPM_SCMI_MAGIC_NUMBER) && !ret) {
			cfg.bucks_data = (struct odpm_bucks_data *)
					sspm_sbuf_get(odpm_buck_rvalue.r1);
			cfg.buck_cnt = odpm_buck_rvalue.r2 & ODPM_SCMI_VAL_MASK;

			if (cfg.buck_cnt > ODPM_BUCK_NUM_VALID_MAX) {
				pr_notice("[ODPM] - invalid buck_cnt = %u\n",
					  cfg.buck_cnt);
				cfg.buck_cnt = 0;
				cfg.err |= ODPM_RET_SIZE_ERR;
			} else if (cfg.bucks_cfg == NULL) {
				cfg.bucks_cfg = kmalloc_array(cfg.buck_cnt,
					sizeof(struct odpm_bucks_cfg), GFP_KERNEL);
			}
		}
	}

	if (init || (recovery && (cfg.err & ODPM_ACT_GET_RAIL_SRAM))) {
		ret |= odpm_send_event(ODPM_ACT_GET_RAIL_SRAM,
				       &odpm_rail_rvalue);
		if (((odpm_rail_rvalue.r2 & ODPM_SCMI_MAGIC_NUMBER) ==
			ODPM_SCMI_MAGIC_NUMBER) && !ret) {
			cfg.rails_data = (struct odpm_rails_data *)
					sspm_sbuf_get(odpm_rail_rvalue.r1);
			cfg.rail_cnt = odpm_rail_rvalue.r2 & ODPM_SCMI_VAL_MASK;

			if (cfg.rail_cnt > ODPM_RAIL_NUM_VALID_MAX) {
				pr_notice("[ODPM] - invalid rail_cnt = %u\n",
					  cfg.rail_cnt);
				cfg.rail_cnt = 0;
				cfg.err |= ODPM_RET_SIZE_ERR;
			} else if (cfg.rails_cfg == NULL) {
				cfg.rails_cfg = kmalloc_array(cfg.rail_cnt,
				    sizeof(struct odpm_rails_cfg), GFP_KERNEL);
			}
		}
	}

	mutex_unlock(&odpm_cfg_data_mutex);
#endif

	return ret;
}

static ssize_t u32_data_read(struct file *fp, char __user *userbuf,
			     size_t count, loff_t *f_pos)
{
	unsigned int *v = pde_data(file_inode(fp));
	int len = 0;
	char *p = dbgbuf;

	if (!userbuf || !v)
		return -EINVAL;

	p[0] = '\0';

	log("%u\n", *v);

	len = p - dbgbuf;
	return simple_read_from_buffer(userbuf, count, f_pos, dbgbuf, len);
}
static const struct proc_ops u32_data_fops = {
	.proc_read = u32_data_read,
};
static ssize_t u64_data_read(struct file *fp, char __user *userbuf,
			     size_t count, loff_t *f_pos)
{
	unsigned long long *v = pde_data(file_inode(fp));
	int len = 0;
	char *p = dbgbuf;

	if (!userbuf || !v)
		return -EINVAL;

	p[0] = '\0';

	log("%llu\n", *v);

	len = p - dbgbuf;
	return simple_read_from_buffer(userbuf, count, f_pos, dbgbuf, len);
}
static const struct proc_ops u64_data_fops = {
	.proc_read = u64_data_read,
};

static int __odpm_data_sync(void)
{
	int i, ret = ODPM_RET_PLAT_ERR;

	/* prevented no any change during data sync */
	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.root_data || !cfg.bucks_data || !cfg.rails_data || !cfg.bucks_cfg || !cfg.rails_cfg)
		goto END;

	for (i = 0; cfg.bucks_cfg && i < cfg.buck_cnt; i++)
		cfg.bucks_cfg[i].avg_power = 0;

	for (i = 0; cfg.rails_cfg && i < cfg.rail_cnt; i++) {
		unsigned long long delta_time = 0;
		unsigned long long acc_time = 0;
		unsigned int delta_energy = 0;
		unsigned int acc_energy = 0;
		unsigned int avg_power = 0;
		unsigned int buck_id = cfg.rails_cfg[i].buck_id;

		acc_time = readq(&cfg.rails_data[i].acc_time);
		acc_energy = readl(&cfg.rails_data[i].acc_energy);

		if (acc_energy >= cfg.rails_cfg[i].last_acc_energy) {
			delta_energy = acc_energy - cfg.rails_cfg[i].last_acc_energy;
		} else {
			/* means overflow happened */
			delta_energy = (UINT_MAX - cfg.rails_cfg[i].last_acc_energy + 1) + acc_energy;
		}

		if (acc_time >= cfg.rails_cfg[i].last_acc_time) {
			delta_time = acc_time - cfg.rails_cfg[i].last_acc_time;
		} else {
			/* means 64 bits overflow happened */
			delta_time = (ULLONG_MAX - cfg.rails_cfg[i].last_acc_time + 1) + acc_time;
		}

		if (delta_time != 0) {
			/* 1uJ * 1000 / 1us = 1mW */
			avg_power = delta_energy * 1000 / delta_time;
			cfg.rails_cfg[i].avg_power = avg_power;
			if (buck_id < cfg.buck_cnt)
				cfg.bucks_cfg[buck_id].avg_power += avg_power;
		}

		if (delta_energy) {
			cfg.rails_cfg[i].acc_energy += delta_energy;
			if (buck_id < cfg.buck_cnt)
				cfg.bucks_cfg[buck_id].acc_energy += delta_energy;
		}

		cfg.rails_cfg[i].last_acc_energy = acc_energy;
		cfg.rails_cfg[i].last_acc_time = acc_time;
		cfg.rails_cfg[i].acc_time += delta_time;
	}
	ret = ODPM_RET_SUCCESS;

END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}

static int odpm_state_dump(char **p)
{
	int i, j, ret = ODPM_RET_PLAT_ERR;

	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.root_data || !cfg.bucks_cfg || !cfg.rails_cfg || !p)
		goto END;

	log_p("odpm state (%lx):\n", (uintptr_t)cfg.root_data);

	for (i = 0; cfg.bucks_cfg && i < cfg.buck_cnt; i++) {
		log_p("\tbuck %s\n", cfg.bucks_cfg[i].name);

		for (j = 0; cfg.rails_cfg && j < cfg.rail_cnt; j++) {
			if (cfg.rails_cfg[j].buck_id != i)
				continue;

			log_p("\t\trail %s class_flag %d sw_id %d\n",
				cfg.rails_cfg[j].name,
				cfg.rails_cfg[j].class_flag,
				cfg.rails_cfg[j].sw_id);
		}
	}
	ret = ODPM_RET_SUCCESS;

END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}

static int odpm_data_sync(void)
{
	int ret = 0;

	/* prevented no state change during update data */
	mutex_lock(&odpm_cfg_data_mutex);
	if (cfg.enable && cfg.root_data) {
		mutex_lock(&odpm_data_sync_mutex);

		/* send event to update data */
		ret |= odpm_send_event(ODPM_ACT_UPDATE_DATA, NULL);

		/* wait for data sync complete */
		while (readl(&cfg.root_data->snapshot_ready) != 1)
			;

		mutex_unlock(&odpm_cfg_data_mutex);

		/* sync data to local structure */
		ret |= __odpm_data_sync();

		/* clear snapshot ready */
		ret |= odpm_send_event(ODPM_ACT_SYNC_DATA_COMPLETED, NULL);

		mutex_unlock(&odpm_data_sync_mutex);
	} else {
		mutex_unlock(&odpm_cfg_data_mutex);
	}

	return ret;
}

/* odpm interfaces for requesting rails energy data */
int odpm_get_is_enable(bool *is_enable)
{
	int ret = ODPM_RET_ARGS_INVAL;

	if (!is_enable)
		goto END;

	mutex_lock(&odpm_cfg_data_mutex);

	*is_enable = cfg.enable;
	ret = ODPM_RET_SUCCESS;

	mutex_unlock(&odpm_cfg_data_mutex);

END:

	return ret;
}
EXPORT_SYMBOL(odpm_get_is_enable);

int odpm_get_bucks_num(unsigned int *num)
{
	int ret = ODPM_RET_PLAT_ERR;

	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.sspm_ready || !cfg.root_data)
		goto END;

	if (!num) {
		ret = ODPM_RET_ARGS_INVAL;
		goto END;
	}

	*num = cfg.buck_cnt;
	ret = ODPM_RET_SUCCESS;

END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}
EXPORT_SYMBOL(odpm_get_bucks_num);

int odpm_get_rails_num(unsigned int *num)
{
	int ret = ODPM_RET_PLAT_ERR;

	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.sspm_ready || !cfg.root_data)
		goto END;

	if (!num) {
		ret = ODPM_RET_ARGS_INVAL;
		goto END;
	}

	*num = cfg.rail_cnt;
	ret = ODPM_RET_SUCCESS;

END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}
EXPORT_SYMBOL(odpm_get_rails_num);

int odpm_get_buck_id(unsigned int rail_id, unsigned int *buck_id)
{
	int ret = ODPM_RET_PLAT_ERR;

	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.sspm_ready || !cfg.root_data)
		goto END;

	if (!buck_id || rail_id >= cfg.rail_cnt) {
		ret = ODPM_RET_ARGS_INVAL;
		goto END;
	}

	*buck_id = cfg.rails_cfg[rail_id].buck_id;
	ret = ODPM_RET_SUCCESS;
END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}
EXPORT_SYMBOL(odpm_get_buck_id);


int odpm_get_buck_name(unsigned int buck_id, char **ret_name)
{
	int ret = ODPM_RET_PLAT_ERR;

	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.sspm_ready || !cfg.root_data || !cfg.bucks_cfg)
		goto END;

	if (!ret_name || buck_id >= cfg.buck_cnt) {
		ret = ODPM_RET_ARGS_INVAL;
		goto END;
	}

	*ret_name = cfg.bucks_cfg[buck_id].name;
	ret = ODPM_RET_SUCCESS;

END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}
EXPORT_SYMBOL(odpm_get_buck_name);

int odpm_get_rail_name(unsigned int rail_id, char **ret_name)
{
	int ret = ODPM_RET_PLAT_ERR;

	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.sspm_ready || !cfg.root_data)
		goto END;

	if (!ret_name || rail_id >= cfg.rail_cnt) {
		ret = ODPM_RET_ARGS_INVAL;
		goto END;
	}

	*ret_name = cfg.rails_cfg[rail_id].name;
	ret = ODPM_RET_SUCCESS;

END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}
EXPORT_SYMBOL(odpm_get_rail_name);

int odpm_sync_latest_data(void)
{
	int ret;

	ret = odpm_data_sync();

	return ret;
}
EXPORT_SYMBOL(odpm_sync_latest_data);

int odpm_get_rail_acc_energy(unsigned int rail_num,
			     unsigned long long *acc_energy,
			     unsigned long long *acc_time)
{
	int ret = ODPM_RET_PLAT_ERR;
	int i;

	mutex_lock(&odpm_cfg_data_mutex);

	if (!cfg.sspm_ready || !cfg.root_data || !cfg.rails_data)
		goto END;

	if (rail_num > cfg.rail_cnt || !acc_energy || !acc_time) {
		ret = ODPM_RET_ARGS_INVAL;
		goto END;
	}

	for (i = 0; i < rail_num; i++) {
		acc_energy[i] = cfg.rails_cfg[i].acc_energy;
		acc_time[i] = cfg.rails_cfg[i].acc_time;
	}

	ret = ODPM_RET_SUCCESS;

END:
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}
EXPORT_SYMBOL(odpm_get_rail_acc_energy);

static ssize_t remote_data_read(struct file *fp, char __user *userbuf,
				size_t count, loff_t *f_pos)
{
	return 0;
}
static ssize_t remote_data_write(struct file *fp, const char __user *userbuf,
				 size_t count, loff_t *f_pos)
{
	unsigned int *v = pde_data(file_inode(fp));
	int ret = 0;

	if (!userbuf || !v)
		return -EINVAL;

	if (count >= MTK_ODPM_BUF_WRITESZ)
		return -EINVAL;

	if (kstrtou32_from_user(userbuf, count, 10, v))
		return -EFAULT;

	if ((void *)v == (void *)&odpm_fs_enable) {
		mutex_lock(&odpm_cfg_data_mutex);
		cfg.enable = !!odpm_fs_enable;
		if (cfg.enable == true)
			ret |= odpm_send_event(ODPM_ACT_ENABLE, NULL);
		else
			ret |= odpm_send_event(ODPM_ACT_DISABLE, NULL);
		mutex_unlock(&odpm_cfg_data_mutex);
		if (ret)
			return -EFAULT;

	} else if ((void *)v == (void *)&odpm_fs_debug_mode) {
		mutex_lock(&odpm_cfg_data_mutex);
		cfg.debug_mode = !!odpm_fs_debug_mode;
		if (cfg.debug_mode == true)
			ret |= odpm_send_event(ODPM_ACT_DEBUG_MODE, NULL);
		else
			ret |= odpm_send_event(ODPM_ACT_NORMAL_MODE, NULL);
		mutex_unlock(&odpm_cfg_data_mutex);
		if (ret)
			return -EFAULT;

	} else if ((void *)v == (void *)&odpm_fs_data_sync) {

		if (!!odpm_fs_data_sync) {
			ret |= odpm_data_sync();

			odpm_fs_data_sync = 0;
		}

		if (ret)
			return -EFAULT;
	}

	return count;
}
static const struct proc_ops remote_data_fops = {
	.proc_read = remote_data_read,
	.proc_write = remote_data_write,
};

static ssize_t local_state_read(struct file *fp, char __user *userbuf,
			      size_t count, loff_t *f_pos)
{
	int len = 0;
	char *p = dbgbuf;

	if (*f_pos > 0 || count < len)
		return 0;

	p[0] = '\0';

	odpm_state_dump(&p);
	log("sspm_ready %d\n", cfg.sspm_ready ? 1 : 0);
	log("enable %d\n", cfg.enable ? 1 : 0);
	log("debug_mode %d\n", cfg.debug_mode ? 1 : 0);
	log("err 0x%x\n", cfg.err);
	log("evt err 0x%x\n", cfg.evt_err);

	len = p - dbgbuf;
	return simple_read_from_buffer(userbuf, count, f_pos, dbgbuf, len);
}
static ssize_t local_state_write(struct file *fp, const char __user *userbuf,
			       size_t count, loff_t *f_pos)
{
	unsigned int *v = pde_data(file_inode(fp));

	if (!userbuf || !v)
		return -EINVAL;

	if (count >= MTK_ODPM_BUF_WRITESZ)
		return -EINVAL;

	if (kstrtou32_from_user(userbuf, count, 10, v))
		return -EFAULT;

	return count;
}
static const struct proc_ops local_state_fops = {
	.proc_read = local_state_read,
	.proc_write = local_state_write,
};


static ssize_t local_test_read(struct file *fp, char __user *userbuf,
			      size_t count, loff_t *f_pos)
{
	int ret = ODPM_RET_PLAT_ERR;
	int i, j;
	int len = 0;
	bool is_enable = false;
	unsigned int buck_num, rail_num, buck_id;
	unsigned long long *acc_energy, *acc_time;
	char *p = dbgbuf;
	char *buck_name, *rail_name;

	if (*f_pos > 0 || count < len)
		return 0;

	p[0] = '\0';

	ret = odpm_get_is_enable(&is_enable);
	log("enable = %u\n", is_enable ? 1 : 0);

	ret = odpm_sync_latest_data();

	ret |= odpm_get_bucks_num(&buck_num);
	ret |= odpm_get_rails_num(&rail_num);
	log("buck_num = %u, rail_num = %u\n", buck_num, rail_num);

	acc_energy = kmalloc_array(rail_num,
				   sizeof(unsigned long long), GFP_KERNEL);
	if (!acc_energy) {
		log("acc_energy kmalloc_array failed\n");
		goto ERR;
	}

	acc_time = kmalloc_array(rail_num,
				 sizeof(unsigned long long), GFP_KERNEL);
	if (!acc_time) {
		log("acc_time kmalloc_array failed\n");
		kfree(acc_energy);
		goto ERR;
	}

	ret |= odpm_get_rail_acc_energy(rail_num, acc_energy, acc_time);

	for (i = 0; i < buck_num; i++) {
		ret |= odpm_get_buck_name(i, &buck_name);
		log("buck[%d]'s name = %s\n", i, buck_name);

		for (j = 0; j < rail_num; j++) {
			ret |= odpm_get_buck_id(j, &buck_id);
			if (buck_id != i)
				continue;

			ret |= odpm_get_rail_name(j, &rail_name);
			log("rail[%d]'s name = %s\n", j, rail_name);
			log("rail[%d]'s acc_energy = %llu\n", j, acc_energy[j]);
			log("rail[%d]'s acc_time = %llu\n", j, acc_time[j]);
		}
	}

	log("ret = 0x%x, cfg.err = 0x%x\n", ret, cfg.err);

	kfree(acc_energy);
	kfree(acc_time);

	len = p - dbgbuf;
	return simple_read_from_buffer(userbuf, count, f_pos, dbgbuf, len);

ERR:
	return -ENOMEM;
}
static ssize_t local_test_write(struct file *fp, const char __user *userbuf,
			       size_t count, loff_t *f_pos)
{
	unsigned int *v = pde_data(file_inode(fp));

	if (!userbuf || !v)
		return -EINVAL;

	if (count >= MTK_ODPM_BUF_WRITESZ)
		return -EINVAL;

	if (kstrtou32_from_user(userbuf, count, 10, v))
		return -EFAULT;

	return count;
}
static const struct proc_ops local_test_fops = {
	.proc_read = local_test_read,
	.proc_write = local_test_write,
};

static int odpm_procfs_init(void)
{
	int ret = ODPM_RET_PROCFS_ERR;

	odpm_droot = proc_mkdir("odpm", NULL);

	if (odpm_droot) {
		proc_create("state", 0400, odpm_droot, &local_state_fops);
		proc_create("test", 0600, odpm_droot, &local_test_fops);
		proc_create_data("enable", 0600, odpm_droot, &remote_data_fops,
				 (void *) &odpm_fs_enable);
		proc_create_data("debug_mode", 0600, odpm_droot, &remote_data_fops,
				 (void *) &odpm_fs_debug_mode);
		proc_create_data("data_sync", 0600, odpm_droot, &remote_data_fops,
				 (void *) &odpm_fs_data_sync);
		ret = ODPM_RET_SUCCESS;
	}

	return ret;
}

static int odpm_buck_rail_procfs_init(void)
{
	int ret = ODPM_RET_PROCFS_ERR;
	int i, j;
	struct proc_dir_entry *buck_dir;
	struct proc_dir_entry *rail_dir;

	mutex_lock(&odpm_cfg_data_mutex);
	if (odpm_droot && cfg.bucks_cfg && cfg.rails_cfg) {
		for (i = 0; i < cfg.buck_cnt; i++) {
			/* create buck procfs node from cfg.bucks_cfg[i].name  */
			buck_dir = proc_mkdir(cfg.bucks_cfg[i].name, odpm_droot);

			if (buck_dir) {
				proc_create_data("avg_power",
				0400, buck_dir, &u32_data_fops,
				(void *)&(cfg.bucks_cfg[i].avg_power));

				proc_create_data("acc_energy",
				0400, buck_dir, &u64_data_fops,
				(void *)&(cfg.bucks_cfg[i].acc_energy));
			}

			for (j = 0; j < cfg.rail_cnt && buck_dir; j++) {
				if (cfg.rails_cfg[j].buck_id == i) {
					rail_dir = proc_mkdir(cfg.rails_cfg[j].name,
							      buck_dir);

					if (rail_dir) {
						proc_create_data("avg_power",
						0400, rail_dir, &u32_data_fops,
						(void *)&(cfg.rails_cfg[j].avg_power));

						proc_create_data("acc_energy",
						0400, rail_dir, &u64_data_fops,
						(void *)&(cfg.rails_cfg[j].acc_energy));
					}
				}
			}
		}
		ret = ODPM_RET_SUCCESS;
	}
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}

static int odpm_cfg_init(void)
{
	int ret = ODPM_RET_PROCFS_ERR;
	int i;

	mutex_lock(&odpm_cfg_data_mutex);
	if (cfg.bucks_cfg && cfg.rails_cfg && cfg.bucks_data && cfg.rails_data) {
		for (i = 0; i < cfg.buck_cnt; i++) {
			cfg.bucks_cfg[i].avg_power = 0;
			cfg.bucks_cfg[i].acc_energy = 0;
			strscpy(cfg.bucks_cfg[i].name,
				cfg.bucks_data[i].name, ODPM_ID_NAME_LEN);
		}
		for (i = 0; i < cfg.rail_cnt; i++) {
			unsigned int buck_id = readl(&cfg.rails_data[i].info.buck_id);

			cfg.rails_cfg[i].avg_power = 0;
			cfg.rails_cfg[i].acc_energy = 0;
			cfg.rails_cfg[i].last_acc_time = 0;
			cfg.rails_cfg[i].last_acc_energy = 0;
			cfg.rails_cfg[i].class_flag =
				buck_id >> ODPM_CLASS_FLAG_SHIFT & ODPM_CLASS_FLAG_MASK;
			cfg.rails_cfg[i].sw_id =
				buck_id >> ODPM_SW_ID_SHIFT & ODPM_SW_ID_MASK;
			cfg.rails_cfg[i].buck_id =
				buck_id >> ODPM_BUCK_ID_SHIFT & ODPM_BUCK_ID_MASK;
			strscpy(cfg.rails_cfg[i].name,
				cfg.rails_data[i].info.name, ODPM_ID_NAME_LEN);
		}
		ret = ODPM_RET_SUCCESS;
	}
	mutex_unlock(&odpm_cfg_data_mutex);

	return ret;
}

static int __init odpm_ipi_init(void)
{
	unsigned int ret = ODPM_RET_SCMI_ERR;

	/* for AP to SSPM */
#if IS_ENABLED(CONFIG_MTK_TINYSYS_SCMI)
	tinfo = get_scmi_tinysys_info();

	if (!tinfo) {
		pr_info("get scmi info fail\n");
		return ret;
	}

	ret = of_property_read_u32(tinfo->sdev->dev.of_node, "scmi-apmcupm",
			&scmi_apmcupm_id);

	mutex_lock(&odpm_cfg_data_mutex);
	if (ret) {
		pr_info("get scmi-apmcupm fail, ret %d\n", ret);
		cfg.sspm_ready = false;
	} else {
		cfg.sspm_ready = true;
	}
	mutex_unlock(&odpm_cfg_data_mutex);
#endif

	return ret;
}

static int __init odpm_parsing_nodes(void)
{
	struct device_node *odpm_node = NULL;
	char odpm_desc[] = "mediatek,mtk-odpm";
	u32 val = 0;
	int ret = 0;

	/* find the root node in dts */
	odpm_node = of_find_compatible_node(NULL, NULL, odpm_desc);
	if (!odpm_node) {
		pr_notice("[ODPM] unable to find device node\n");
		return -ENOENT;
	}

	/* find the node and get the value */
	ret = of_property_read_u32(odpm_node, "enable", &val);
	if (ret) {
		pr_notice("[ODPM] fail to get enable property from dts\n");
		return -EINVAL;
	}

	mutex_lock(&odpm_cfg_data_mutex);
	cfg.enable = !!val;
	mutex_unlock(&odpm_cfg_data_mutex);

	return ODPM_RET_SUCCESS;
}

static int __init odpm_init(void)
{
	int ret;

	ret = odpm_parsing_nodes();
	/* if an error occurs while parsing the nodes, return directly */
	if (ret == -ENOENT || ret == -EINVAL) {
		pr_notice("[ODPM] feature not support\n");
		goto END;
	}

	/* register ipi for AP2SSPM communication */
	odpm_ipi_init();

	if (cfg.sspm_ready) {
		/* get sspm sram (init = true, recovery = false)*/
		odpm_get_sspm_sram(true, false);

		if (cfg.evt_err) {
			/* TODO: if scmi timeout, recovery routine */
			/* must included init of cfg/procfs */
			pr_notice("[ODPM] event error = %u\n", cfg.evt_err);
			goto END;
		}

		/* config info initialization */
		ret = odpm_cfg_init();

		/* create odpm procfs node */
		if (!ret) {
			ret = odpm_procfs_init();

			/* create buck and rail procfs node */
			ret |= odpm_buck_rail_procfs_init();
		}

		if (cfg.enable) {
			/* send enable event to sspm */
			odpm_send_event(ODPM_ACT_ENABLE, NULL);
		}
	}

END:
	return 0;
}
module_init(odpm_init);

static void __exit odpm_procfs_exit(void)
{
	remove_proc_entry("odpm", NULL);
}

static void __exit odpm_exit(void)
{
	mutex_lock(&odpm_cfg_data_mutex);

	if (cfg.debug_mode && cfg.sspm_ready)
		odpm_send_event(ODPM_ACT_NORMAL_MODE, NULL);

	if (cfg.enable && cfg.sspm_ready)
		odpm_send_event(ODPM_ACT_DISABLE, NULL);

	kfree(cfg.bucks_cfg);
	kfree(cfg.rails_cfg);

	mutex_unlock(&odpm_cfg_data_mutex);

	/* remove debugfs node */
	odpm_procfs_exit();
}
module_exit(odpm_exit);

MODULE_DESCRIPTION("Mediatek ODPM driver");
MODULE_AUTHOR("Yun-Chen <Yun-Chen.Hsieh@mediatek.com>");
MODULE_LICENSE("GPL");
