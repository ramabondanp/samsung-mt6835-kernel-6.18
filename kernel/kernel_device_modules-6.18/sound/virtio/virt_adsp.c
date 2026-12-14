// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virt-adsp: Virtio adsp device
 */
#include <linux/cdev.h>
#include <linux/fs.h>
#include <linux/types.h>
#include <linux/uaccess.h>
#if IS_ENABLED(CONFIG_SND_VIRT_ADSP_IN_SCP)
#include "scp.h"
#else
#include <adsp_helper.h>
#endif
#include "virt_adsp.h"

#define AUDIO_DSP_IOC_MAGIC 'a'
#define AUDIO_DSP_IOCTL_ADSP_REG_FEATURE  \
	_IOW(AUDIO_DSP_IOC_MAGIC, 0, unsigned int)
#define AUDIO_DSP_IOCTL_ADSP_QUERY_STATUS \
	_IOR(AUDIO_DSP_IOC_MAGIC, 1, unsigned int)
#define AUDIO_DSP_IOCTL_ADSP_RESET_CBK \
	_IOR(AUDIO_DSP_IOC_MAGIC, 2, unsigned int)
union ioctl_param {
	struct {
		uint16_t enable;
		uint16_t fid;
	} cmd0;
	struct {
		int16_t flag;
		uint16_t cid;
	} cmd1;
};
#if IS_ENABLED(CONFIG_SND_VIRT_ADSP_IN_SCP)
#define VIRT_ADSP_DEV_NAME	"virt_adsp_in_scp"
#else
#define VIRT_ADSP_DEV_NAME	"virt_adsp"
#endif
/* character device structures */
const char *virt_adsp_dev_name = VIRT_ADSP_DEV_NAME;
static dev_t virt_adsp_dev;
static struct cdev virt_adsp_cdev;
static struct class *virt_adsp_class;
static struct device *virt_adsp_device;
static struct snd_kcontrol *virt_adsp_reg_feature_kctl;
static struct snd_kcontrol *virt_adsp_query_status_kctl;

static int virt_adsp_open(struct inode *inode, struct file *file)
{
	return nonseekable_open(inode, file);
}

static long virt_adsp_ioctl(
	struct file *filp, unsigned int cmd, unsigned long arg)
{
	int ret = 0;
	union ioctl_param t;
	struct snd_ctl_elem_value elem_value;

	switch (cmd) {
	case AUDIO_DSP_IOCTL_ADSP_REG_FEATURE: {
		if (copy_from_user(&t, (void *)arg, sizeof(t))) {
			ret = -EFAULT;
			break;
		}

		if (virt_adsp_reg_feature_kctl) {
			pr_debug("[%s][%d] kctl:%p, name:%s, count:%d\n", __func__, __LINE__,
					virt_adsp_reg_feature_kctl, virt_adsp_reg_feature_kctl->id.name,
					virt_adsp_reg_feature_kctl->count);
			memset(&elem_value, 0, sizeof(struct snd_ctl_elem_value));
			memcpy(&elem_value.id, &virt_adsp_reg_feature_kctl->id,
					sizeof(struct snd_ctl_elem_id));
			elem_value.value.integer.value[0] = t.cmd0.enable;
			elem_value.value.integer.value[1] = t.cmd0.fid;
			virt_adsp_reg_feature_kctl->put(virt_adsp_reg_feature_kctl, &elem_value);
			pr_info("[%s][%d] kctl:%p, name:%s set kctl done\n", __func__, __LINE__,
					virt_adsp_reg_feature_kctl, virt_adsp_reg_feature_kctl->id.name);
		}
		break;
	}
	case AUDIO_DSP_IOCTL_ADSP_QUERY_STATUS: {
		if (copy_from_user(&t, (void *)arg, sizeof(t))) {
			ret = -EFAULT;
			break;
		}

		if (virt_adsp_query_status_kctl) {
			pr_info("[%s][%d] kctl:%p, name:%s, count:%d\n", __func__, __LINE__,
					virt_adsp_query_status_kctl, virt_adsp_query_status_kctl->id.name,
					virt_adsp_query_status_kctl->count);
			memset (&elem_value, 0, sizeof(struct snd_ctl_elem_value));
			memcpy(&elem_value.id, &virt_adsp_query_status_kctl->id,
					sizeof(struct snd_ctl_elem_id));
			virt_adsp_query_status_kctl->get(virt_adsp_query_status_kctl, &elem_value);
			pr_info("[%s][%d] kctl:%p, name:%s, count:%d, value:%ld, %ld\n", __func__, __LINE__,
					virt_adsp_query_status_kctl, virt_adsp_query_status_kctl->id.name,
					virt_adsp_query_status_kctl->count,
					elem_value.value.integer.value[0],
					elem_value.value.integer.value[1]);
			if (t.cmd1.cid == 0 || t.cmd1.cid == 1)
				t.cmd1.flag = elem_value.value.integer.value[t.cmd1.cid];
			else if (t.cmd1.cid == 2)
				t.cmd1.flag = elem_value.value.integer.value[0];
		}

		pr_info("[%s][%d] cid:%d, flag:%d cmd:%u, virt_adsp_reg_feature_kctl:%p, virt_adsp_query_status_kctl:%p\n",
				__func__, __LINE__,
				t.cmd1.cid, t.cmd1.flag, cmd, virt_adsp_reg_feature_kctl,
				virt_adsp_query_status_kctl);
		if (copy_to_user((void __user *)arg, &t, sizeof(t))) {
			ret = -EFAULT;
			break;
		}
		break;
	}
	default:
		pr_debug("%s(), invalid ioctl cmd\n", __func__);
	}

	if (ret < 0)
		pr_info("%s(), ioctl error %d\n", __func__, ret);

	return ret;
}

static long virt_adsp_compat_ioctl(
	struct file *file, unsigned int cmd, unsigned long arg)
{
	if (!file->f_op || !file->f_op->unlocked_ioctl) {
		pr_notice("op null\n");
		return -ENOTTY;
	}
	return file->f_op->unlocked_ioctl(file, cmd, arg);
}

const struct file_operations virt_adsp_fops = {
	.owner = THIS_MODULE,
	.open = virt_adsp_open,
	.unlocked_ioctl = virt_adsp_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = virt_adsp_compat_ioctl,
#endif
};

void virt_adsp_set_reg_feature_kctl(struct snd_kcontrol *kctl)
{
	pr_info("[%s][%d] kctl:%p\n", __func__, __LINE__, kctl);
	virt_adsp_reg_feature_kctl = kctl;
}

void virt_adsp_clear_reg_feature_kctl(void)
{
	pr_info("[%s][%d]\n", __func__, __LINE__);
	virt_adsp_reg_feature_kctl = NULL;
}

void virt_adsp_set_query_status_kctl(struct snd_kcontrol *kctl)
{
	pr_info("[%s][%d] kctl:%p\n", __func__, __LINE__, kctl);
	virt_adsp_query_status_kctl = kctl;
}

void virt_adsp_clear_query_status_kctl(void)
{
	pr_info("[%s][%d]\n", __func__, __LINE__);
	virt_adsp_query_status_kctl = NULL;
}

int create_virt_adsp_device(void)
{
	int err = 0;

	err = alloc_chrdev_region(&virt_adsp_dev, 0, 1, virt_adsp_dev_name);
	if (err < 0) {
		pr_err("[%s][%d] Fail to alloc character region err(%d)\n",
		__func__, __LINE__, err);
		return err;
	}

	pr_info("[%s][%d] Alloc character device(%u) err(%d) => Init character device\n",
			__func__, __LINE__, virt_adsp_dev, err);
	cdev_init(&virt_adsp_cdev, &virt_adsp_fops);

	err = cdev_add(&virt_adsp_cdev, virt_adsp_dev, 1);
	if (err < 0) {
		pr_err("[%s][%d] Fail to add character device err(%d)\n", __func__, __LINE__, err);
		return err;
	}
	pr_info("[%s][%d] Add character device ret(%d)\n", __func__, __LINE__, err);

	virt_adsp_class = class_create(virt_adsp_dev_name);
	if (IS_ERR(virt_adsp_class)) {
		err = PTR_ERR(virt_adsp_class);
		pr_info("[%s][%d] Fail to create class err(%d)\n", __func__, __LINE__, err);
		return err;
	}

	virt_adsp_device = device_create(virt_adsp_class, NULL, virt_adsp_dev, NULL, virt_adsp_dev_name);
	if (IS_ERR(virt_adsp_device)) {
		err = PTR_ERR(virt_adsp_device);
		pr_info("[%s][%d] Fail to create device err(%d)\n", __func__, __LINE__, err);
		return err;
	}

	return 0;
}

#if IS_ENABLED(CONFIG_SND_VIRT_ADSP_IN_SCP)
void send_adsp_recovery_event_to_hal(uint32_t cmd_type)
{
	struct device *dev = virt_adsp_device;

	if (!dev)
		return;

	switch (cmd_type) {
	case SCP_EVENT_STOP:
		kobject_uevent(&dev->kobj, KOBJ_OFFLINE);
		break;
	case SCP_EVENT_READY:
		kobject_uevent(&dev->kobj, KOBJ_ONLINE);
		break;
	default:
		pr_info("%s, ignore event %u", __func__, cmd_type);
		break;
	}
}
#else
void send_adsp_recovery_event_to_hal(uint32_t cmd_type)
{
	struct device *dev = virt_adsp_device;

	if (!dev)
		return;

	switch (cmd_type) {
	case ADSP_EVENT_STOP:
		kobject_uevent(&dev->kobj, KOBJ_OFFLINE);
		break;
	case ADSP_EVENT_READY:
		kobject_uevent(&dev->kobj, KOBJ_ONLINE);
		break;
	default:
		pr_info("%s, ignore event %u", __func__, cmd_type);
		break;
	}
}
#endif
EXPORT_SYMBOL(send_adsp_recovery_event_to_hal);

