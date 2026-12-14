// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virt-ipi: Virtio ipi device
 */
#include <linux/cdev.h>
#include <linux/fs.h>
#include <linux/types.h>
#include <linux/uaccess.h>
#include <linux/dma-mapping.h>
#include <sound/memalloc.h>
#include <linux/vmalloc.h>
#include "audio_messenger_ipi.h"
#include "audio_task.h"
#include "virt_ipi.h"

#ifdef pr_fmt
#undef pr_fmt
#endif
#define pr_fmt(fmt) "[IPI][MSG] %s(), " fmt "\n", __func__


#ifdef ipi_dbg
#undef ipi_dbg
#endif

#define ipi_dbg(x...) pr_info(x)

#define AUDIO_IPI_DEVICE_NAME "audio_ipi"
#define AUDIO_IPI_IOC_MAGIC 'i'

#define AUDIO_IPI_IOCTL_SEND_MSG_ONLY _IOW(AUDIO_IPI_IOC_MAGIC, 0, unsigned int)
#define AUDIO_IPI_IOCTL_SEND_PAYLOAD  _IOW(AUDIO_IPI_IOC_MAGIC, 1, unsigned int)
#define AUDIO_IPI_IOCTL_SEND_DRAM     _IOW(AUDIO_IPI_IOC_MAGIC, 2, unsigned int)

#define AUDIO_IPI_IOCTL_LOAD_SCENE   _IOW(AUDIO_IPI_IOC_MAGIC, 10, unsigned int)

#define AUDIO_IPI_IOCTL_INIT_DSP     _IOW(AUDIO_IPI_IOC_MAGIC, 20, unsigned int)
#define AUDIO_IPI_IOCTL_REG_DMA      _IOW(AUDIO_IPI_IOC_MAGIC, 21, unsigned int)
#define MAX_IPI_DMA_SIZE (768 * 1024)
#define DMA_WB_BUFFER_SIZE (4096)
#define AUDIO_LOAD_TASK_SCENE (3)
#define AUDIO_INIT_DSP (4)
#define AUDIO_REG_DMA (5)

#define VIRT_IPI_DEV_NAME	"virt_ipi"

const char *virt_ipi_dev_name = VIRT_IPI_DEV_NAME;
struct ipi_dram {
	int size;
	phys_addr_t phy_addr;
	void *virt_addr;
};

struct audio_task_info_t {
	uint32_t dsp_id;            /* dsp_id_t */
	uint8_t  is_dsp_support;    /* dsp_id supported or not */
	uint8_t  is_adsp;           /* adsp(HiFi) or not */
	uint8_t  is_scp;            /* scp(CM4) or not */
	uint8_t  task_ctrl;         /* task controller scene # */
};

struct audio_ipi_reg_dma_t {
	uint32_t magic_header;
	uint8_t task;
	uint8_t reg_flag; /* 1: register, 0: unregister */
	uint16_t __reserved;

	uint32_t a2d_size;
	uint32_t d2a_size;
	uint32_t magic_footer;
};

struct virt_ipi_dump_info {
	struct completion wait_ipi_completion;
	uint8_t *tmp_buf_k2h;
	DECLARE_KFIFO(vadsp_dump_queue, struct adsp_ipi_event, MAX_VADSP_DUMP_QUEUE_SIZE);
};

struct virt_ipi {
	dev_t dev;
	struct cdev cdev;
	struct class *ipi_class;
	struct device *ipi_device;
	struct snd_kcontrol *ipi_kctl;
	struct ipi_dram ipi_msg_dram;
	struct ipi_dram ipi_dma_dram;
	struct ipi_dram task_info_dram;
	struct ipi_dram ipi_dma_wb_dram;
	struct ipi_dram ipi_reg_dma_dram;
};

static struct virt_ipi_dump_info ipi_dump_info;
static struct virt_ipi ipi;
static DEFINE_MUTEX(init_dsp_lock);
static DEFINE_MUTEX(audio_load_task_mutex);
static DEFINE_MUTEX(reg_dma_lock);

static int virt_ipi_open(struct inode *inode, struct file *file)
{
	return nonseekable_open(inode, file);
}

static inline uint32_t _msg_len_of_type(const uint8_t data_type)
{
	uint32_t msg_len = 0;

	switch (data_type) {
	case AUDIO_IPI_MSG_ONLY:
		msg_len = IPI_MSG_HEADER_SIZE;
		break;
	case AUDIO_IPI_PAYLOAD:
		msg_len = MAX_IPI_MSG_BUF_SIZE;
		break;
	case AUDIO_IPI_DMA:
		msg_len = IPI_MSG_HEADER_SIZE + IPI_MSG_DMA_INFO_SIZE;
		break;
	default:
		pr_info("%d not support!!", data_type);
		msg_len = IPI_MSG_HEADER_SIZE;
	}

	return msg_len;
}

static uint16_t _get_message_buf_size(const struct ipi_msg_t *p_ipi_msg)
{
	if (p_ipi_msg->data_type == AUDIO_IPI_MSG_ONLY)
		return IPI_MSG_HEADER_SIZE;
	else if (p_ipi_msg->data_type == AUDIO_IPI_PAYLOAD)
		return (IPI_MSG_HEADER_SIZE + p_ipi_msg->payload_size);
	else if (p_ipi_msg->data_type == AUDIO_IPI_DMA)
		return (IPI_MSG_HEADER_SIZE + IPI_MSG_DMA_INFO_SIZE);
	else
		return 0;
}


static int _check_msg_format(const struct ipi_msg_t *p_ipi_msg, unsigned int len)
{
	if (p_ipi_msg->magic != IPI_MSG_MAGIC_NUMBER) {
		pr_notice("magic 0x%x error!!", p_ipi_msg->magic);
		return -1;
	}

	if (p_ipi_msg->task_scene >= TASK_SCENE_SIZE) {
		pr_notice("task_scene %d error!!", p_ipi_msg->task_scene);
		return -1;
	}

	if (p_ipi_msg->source_layer >= AUDIO_IPI_LAYER_FROM_SIZE) {
		pr_notice("source_layer %d error!!", p_ipi_msg->source_layer);
		return -1;
	}

	if (p_ipi_msg->target_layer >= AUDIO_IPI_LAYER_TO_SIZE) {
		pr_notice("target_layer %d error!!", p_ipi_msg->target_layer);
		return -1;
	}

	if (p_ipi_msg->data_type >= AUDIO_IPI_TYPE_SIZE) {
		pr_notice("data_type %d error!!", p_ipi_msg->data_type);
		return -1;
	}

	if (p_ipi_msg->ack_type > AUDIO_IPI_MSG_DIRECT_SEND &&
	    p_ipi_msg->ack_type != AUDIO_IPI_MSG_CANCELED) {
		pr_notice("ack_type %d error!!", p_ipi_msg->ack_type);
		return -1;
	}

	if (_get_message_buf_size(p_ipi_msg) > len) {
		pr_notice("len 0x%x error!!", len);
		return -1;
	}

	if (p_ipi_msg->data_type == AUDIO_IPI_PAYLOAD) {
		if (p_ipi_msg->payload_size == 0 ||
		    p_ipi_msg->payload_size > MAX_IPI_MSG_PAYLOAD_SIZE) {
			DUMP_IPI_MSG("payload_size error!!", p_ipi_msg);
			return -1;
		}
	}

	if (p_ipi_msg->data_type == AUDIO_IPI_DMA) {
		if (p_ipi_msg->dma_addr == NULL) {
			DUMP_IPI_MSG("dma addr null!!", p_ipi_msg);
			return -1;
		}
		if (p_ipi_msg->dma_info.data_size == 0 &&
		    p_ipi_msg->dma_info.hal_buf.data_size == 0) {
			DUMP_IPI_MSG("dma data_size error!!", p_ipi_msg);
			return -1;
		}
	}

	return 0;
}

static int _parsing_ipi_msg_from_user_space(
	void __user *user_data_ptr,
	uint8_t data_type)
{
	struct ipi_msg_t ipi_msg;
	uint32_t msg_len = 0;
	struct snd_ctl_elem_value elem_value;
	struct ipi_msg_dma_info_t *dma_info = NULL;
	struct aud_data_t *wb_dram = NULL;
	uint32_t hal_data_size = 0;
	void *copy_hal_data = NULL;
	uint32_t hal_wb_buf_size = 0;
	void __user *hal_wb_buf_addr = NULL;
	phys_addr_t dram_buf = 0;
	void *dram_buf_virt = NULL;
	int retval = 0;


	/* get message size to read */
	msg_len = _msg_len_of_type(data_type);
	if (msg_len > sizeof(struct ipi_msg_t))  {
		pr_notice("msg_len %u > %zu!!",
			  msg_len, sizeof(struct ipi_msg_t));
		retval = -1;
		goto parsing_exit;
	}

	memset(&ipi_msg, 0, sizeof(struct ipi_msg_t));
	retval = copy_from_user(&ipi_msg, user_data_ptr, msg_len);
	if (retval != 0) {
		pr_notice("msg copy_from_user retval %d", retval);
		goto parsing_exit;
	}
	if (ipi_msg.data_type != data_type) { /* double check */
		pr_notice("data_type %d != %d", ipi_msg.data_type, data_type);
		retval = -1;
		goto parsing_exit;
	}
	if (ipi_msg.source_layer != AUDIO_IPI_LAYER_FROM_HAL) {
		pr_notice("source_layer %d != %d", ipi_msg.source_layer, AUDIO_IPI_LAYER_FROM_HAL);
		retval = -1;
		goto parsing_exit;
	}
	msg_len = _get_message_buf_size(&ipi_msg);
	retval = _check_msg_format(&ipi_msg, msg_len);
	if (retval != 0)
		goto parsing_exit;


	ipi_dbg("task %d msg 0x%x, data_type %d", ipi_msg.task_scene, ipi_msg.msg_id, data_type);

	/* get dma buf if need */
	dma_info = &ipi_msg.dma_info;
	wb_dram = &dma_info->wb_dram;

	if (data_type == AUDIO_IPI_DMA) {
		/* check DMA & Write-Back size */
		hal_data_size = dma_info->hal_buf.data_size;
		if (hal_data_size > MAX_DSP_DMA_WRITE_SIZE) {
			DUMP_IPI_MSG("hal_data_size error!!", &ipi_msg);
			retval = -1;
			goto parsing_exit;
		}
		hal_wb_buf_size = dma_info->hal_buf.memory_size;
		if (hal_wb_buf_size > MAX_DSP_DMA_WRITE_SIZE) {
			DUMP_IPI_MSG("hal_wb_buf_size error!!", &ipi_msg);
			retval = -1;
			goto parsing_exit;
		}

		/* get hal data & write hal data to DRAM */
		copy_hal_data = vmalloc(hal_data_size);
		if (copy_hal_data == NULL) {
			retval = -ENOMEM;
			goto parsing_exit;
		}
		retval = copy_from_user(
				 copy_hal_data,
				 (void __user *)dma_info->hal_buf.addr,
				 hal_data_size);
		if (retval != 0) {
			pr_notice("dma copy_from_user retval %d", retval);
			goto parsing_exit;
		}

		dma_info->data_size = hal_data_size;
		if (ipi.ipi_dma_dram.virt_addr)
			memcpy(ipi.ipi_dma_dram.virt_addr, copy_hal_data, hal_data_size);

		/* write back result to hal later, like get parameter */
		hal_wb_buf_addr = (void __user *)dma_info->hal_buf.addr;
		ipi_msg.dma_info.hal_buf.addr = (void *)ipi.ipi_dma_dram.phy_addr;
		ipi_dbg(
			"write region copy_hal_data(%p), hal_data_size %d, hal_wb_buf_size %d"
			, copy_hal_data, hal_data_size, hal_wb_buf_size);
		if (hal_wb_buf_size != 0 && hal_wb_buf_addr != NULL) {
			dram_buf = ipi.ipi_dma_wb_dram.phy_addr;
			dram_buf_virt = ipi.ipi_dma_wb_dram.virt_addr;
			wb_dram->memory_size = hal_wb_buf_size;
			wb_dram->data_size = 0;
			wb_dram->addr_val = dram_buf;
			ipi_dbg(
				"hal_wb_buf_addr(%p), wb dram_buf(%llx), hal_wb_buf_size(%d)"
				, hal_wb_buf_addr, dram_buf, hal_wb_buf_size);

			/* force need ack to get scp info */
			if (ipi_msg.ack_type != AUDIO_IPI_MSG_NEED_ACK) {
				pr_notice("task %d msg 0x%x need ack!!",
					  ipi_msg.task_scene, ipi_msg.msg_id);
				ipi_msg.ack_type = AUDIO_IPI_MSG_NEED_ACK;
			}
		}
	}

	if (ipi.ipi_msg_dram.virt_addr)
		memcpy(ipi.ipi_msg_dram.virt_addr, &ipi_msg, msg_len);
	// call kcontrol here
	if (ipi.ipi_kctl) {
		memcpy(&elem_value.id, &ipi.ipi_kctl->id,
					sizeof(struct snd_ctl_elem_id));
		elem_value.value.integer64.value[0] = data_type;
		elem_value.value.integer64.value[1] = ipi.ipi_msg_dram.phy_addr;
		pr_debug("[%d] kctl:%p, name:%s, count:%d, value:%lld, %llx\n", __LINE__,
					ipi.ipi_kctl, ipi.ipi_kctl->id.name,
					ipi.ipi_kctl->count,
					elem_value.value.integer64.value[0],
					elem_value.value.integer64.value[1]);
		ipi.ipi_kctl->put(ipi.ipi_kctl, &elem_value);
		pr_debug("[%d] kctl:%p, name:%s set kctl done\n", __LINE__,
				ipi.ipi_kctl, ipi.ipi_kctl->id.name);
		if (ipi.ipi_msg_dram.virt_addr)
			memcpy(&ipi_msg, ipi.ipi_msg_dram.virt_addr, sizeof(struct ipi_msg_t));
	}

	/* write back data to hal */
	if (data_type == AUDIO_IPI_DMA &&
	    hal_wb_buf_size != 0 &&
	    hal_wb_buf_addr != NULL &&
	    wb_dram != NULL &&
	    ipi.ipi_dma_dram.virt_addr != NULL &&
	    ipi_msg.dsp_ret == 1) {
		if (wb_dram->data_size > hal_wb_buf_size) {
			pr_notice("wb_dram->data_size %u > hal_wb_buf_size %u!!",
				  wb_dram->data_size,
				  hal_wb_buf_size);
			ipi_msg.dsp_ret = 0;
		} else if (wb_dram->data_size == 0) {
			pr_notice("ipi wb data sz = 0!! check adsp write");
			ipi_msg.dsp_ret = 0;
		} else {
			retval = copy_to_user(
					 hal_wb_buf_addr,
					 ipi.ipi_dma_dram.virt_addr,
					 wb_dram->data_size);
			if (retval) {
				pr_info("copy_to_user dma err, id = 0x%x",
					ipi_msg.msg_id);
				ipi_msg.dsp_ret = 0;
			}
		}
	}


	/* write back ipi msg to hal */
	if (data_type == AUDIO_IPI_DMA) /* clear sensitive addr info */
		memset(&ipi_msg.dma_info, 0, IPI_MSG_DMA_INFO_SIZE);

	retval = copy_to_user(user_data_ptr,
			      &ipi_msg,
			      sizeof(struct ipi_msg_t));
	if (retval) {
		pr_info("copy_to_user err, id = 0x%x", ipi_msg.msg_id);
		retval = -EFAULT;
	}


parsing_exit:
	if (copy_hal_data != NULL) {
		vfree(copy_hal_data);
		copy_hal_data = NULL;
	}

	ipi_dbg("task %d msg 0x%x, kctl:%p, retval %d",
		ipi_msg.task_scene, ipi_msg.msg_id, ipi.ipi_kctl, retval);

	return retval;
}

static int _audio_load_task(const uint8_t task_scene)
{
	struct snd_ctl_elem_value elem_value;

	mutex_lock(&audio_load_task_mutex);

	if (ipi.ipi_kctl) {
		memcpy(&elem_value.id, &ipi.ipi_kctl->id,
					sizeof(struct snd_ctl_elem_id));
		elem_value.value.integer64.value[0] = AUDIO_LOAD_TASK_SCENE;
		elem_value.value.integer64.value[1] = task_scene;
		pr_info("[%s][%d] kctl:%p, name:%s, count:%d, value:%lld, %llx\n", __func__, __LINE__,
					ipi.ipi_kctl, ipi.ipi_kctl->id.name,
					ipi.ipi_kctl->count,
					elem_value.value.integer64.value[0],
					elem_value.value.integer64.value[1]);
		ipi.ipi_kctl->put(ipi.ipi_kctl, &elem_value);
		pr_info("[%s][%d] kctl:%p, name:%s set kctl done\n", __func__, __LINE__,
				ipi.ipi_kctl, ipi.ipi_kctl->id.name);
	}
	mutex_unlock(&audio_load_task_mutex);

	pr_debug("%s(-), task_scene: %d\n", __func__, task_scene);
	return 0;
}


static int _init_dsp(void __user *user_data_ptr)
{
	struct snd_ctl_elem_value elem_value;
	int retval = 0;

	if (ipi.ipi_kctl) {

		memcpy(&elem_value.id, &ipi.ipi_kctl->id,
					sizeof(struct snd_ctl_elem_id));
		elem_value.value.integer64.value[0] = AUDIO_INIT_DSP;
		elem_value.value.integer64.value[1] = ipi.task_info_dram.phy_addr;
		pr_info("[%s][%d] kctl:%p, name:%s, count:%d, value:%lld, %llx\n", __func__, __LINE__,
					ipi.ipi_kctl, ipi.ipi_kctl->id.name,
					ipi.ipi_kctl->count,
					elem_value.value.integer64.value[0],
					elem_value.value.integer64.value[1]);
		ipi.ipi_kctl->put(ipi.ipi_kctl, &elem_value);
		pr_info("[%s][%d] kctl:%p, name:%s set kctl done\n", __func__, __LINE__,
				ipi.ipi_kctl, ipi.ipi_kctl->id.name);

		if (((void __user *)user_data_ptr) == NULL)
			retval = -EINVAL;
		else {
			if (ipi.task_info_dram.virt_addr != NULL) {
				retval = copy_to_user((void __user *)user_data_ptr,
							  ipi.task_info_dram.virt_addr,
							  ipi.task_info_dram.size);
			} else
				retval = -EINVAL;
		}
		if (retval) {
			pr_info("task info copy_to_user err");
			retval = -EFAULT;
		}
	}

	return retval;
}

static int _reg_dma(void __user *arg)
{
	struct audio_ipi_reg_dma_t dma_reg;
	uint32_t check_sum = 0;
	int retval = 0;
	struct snd_ctl_elem_value elem_value;

	if (((void __user *)arg) == NULL)
		return -1;

	retval = copy_from_user(
			 &dma_reg,
			 (void __user *)arg,
			 sizeof(struct audio_ipi_reg_dma_t));
	if (retval != 0) {
		pr_notice("dma reg copy_from_user retval %d", retval);
		return -1;
	}
	check_sum = dma_reg.magic_footer + dma_reg.magic_header;
	if (check_sum != 0xFFFFFFFF) {
		pr_notice("dma reg check fail! header(0x%x) footer(0x%x)",
			  dma_reg.magic_header,
			  dma_reg.magic_footer);
		return -1;
	}

	mutex_lock(&reg_dma_lock);
	if (ipi.ipi_reg_dma_dram.virt_addr)
		memcpy(ipi.ipi_reg_dma_dram.virt_addr, &dma_reg,
				sizeof(struct audio_ipi_reg_dma_t));
	if (ipi.ipi_kctl) {
		memcpy(&elem_value.id, &ipi.ipi_kctl->id,
					sizeof(struct snd_ctl_elem_id));
		elem_value.value.integer64.value[0] = AUDIO_REG_DMA;
		elem_value.value.integer64.value[1] = ipi.ipi_reg_dma_dram.phy_addr;
		retval = ipi.ipi_kctl->put(ipi.ipi_kctl, &elem_value);
		pr_info("[%d] kctl:%p, name:%s, count:%d, value:%lld, %llx done\n", __LINE__,
				ipi.ipi_kctl, ipi.ipi_kctl->id.name,
				ipi.ipi_kctl->count,
				elem_value.value.integer64.value[0],
				elem_value.value.integer64.value[1]);
	}
	mutex_unlock(&reg_dma_lock);
	return retval;
}

static long virt_ipi_ioctl(
	struct file *file, unsigned int cmd, unsigned long arg)
{
	int retval = 0;

	pr_debug("[%s][%d] cmd = %u, arg = %lu\n", __func__, __LINE__, cmd, arg);

	switch (cmd) {
	case AUDIO_IPI_IOCTL_SEND_MSG_ONLY: {
		retval = _parsing_ipi_msg_from_user_space(
				 (void __user *)arg, AUDIO_IPI_MSG_ONLY);
		break;
	}
	case AUDIO_IPI_IOCTL_SEND_PAYLOAD: {
		retval = _parsing_ipi_msg_from_user_space(
				 (void __user *)arg, AUDIO_IPI_PAYLOAD);
		break;
	}
	case AUDIO_IPI_IOCTL_SEND_DRAM: {
		retval = _parsing_ipi_msg_from_user_space(
				 (void __user *)arg, AUDIO_IPI_DMA);
		break;
	}
	case AUDIO_IPI_IOCTL_LOAD_SCENE: {
		pr_debug("AUDIO_IPI_IOCTL_LOAD_SCENE(%d)", (uint8_t)arg);
		_audio_load_task((uint8_t)arg);
		break;
	}
	case AUDIO_IPI_IOCTL_INIT_DSP: {
		pr_debug("AUDIO_IPI_IOCTL_INIT_DSP");
		mutex_lock(&init_dsp_lock);
		_init_dsp((void __user *)arg);
		mutex_unlock(&init_dsp_lock);
		break;
	}
	case AUDIO_IPI_IOCTL_REG_DMA: {
		retval = _reg_dma((void __user *)arg);
		break;
	}
	default:
		retval = -ENOIOCTLCMD;
		break;
	}
	return retval;
}


static long virt_ipi_compat_ioctl(
	struct file *file, unsigned int cmd, unsigned long arg)
{
	if (!file->f_op || !file->f_op->unlocked_ioctl) {
		pr_notice("op null\n");
		return -ENOTTY;
	}
	return file->f_op->unlocked_ioctl(file, cmd, arg);
}

static int hal_dma_data_convert(
	struct adsp_ipi_event *dump_info,
	struct ipi_msg_t **pp_ipi_msg)
{
	uint8_t *psource_addr = NULL;
	uint64_t read_offset = 0;

	if (pp_ipi_msg == NULL) {
		pr_info("%s() NULL!!  pp_ipi_msg: %p", __func__, pp_ipi_msg);
		return -EFAULT;
	}

	if (dump_info->phy_addr == 0 || dump_info->phy_rp_addr == 0) {
		pr_notice("%s() phy_addr=0x%llx!, phy_rp_addr=0x%llx!!",
			__func__, dump_info->phy_addr, dump_info->phy_rp_addr);
		return -EINVAL;
	}
	if (dump_info->write_size > MAX_DSP_DMA_WRITE_SIZE) {
		pr_notice("%s() %llu > %u!!",
			__func__, dump_info->write_size, MAX_DSP_DMA_WRITE_SIZE);
		return -EOVERFLOW;
	}

	psource_addr = (uint8_t *)phys_to_virt(dump_info->phy_addr) + dump_info->write_offset;
	if (dump_info->write_offset + dump_info->write_size <= dump_info->buffer_size) {
		memcpy((void *)ipi_dump_info.tmp_buf_k2h, (void *)psource_addr, dump_info->write_size);
		read_offset = dump_info->write_offset + dump_info->write_size;
	} else {
		memcpy((void *)ipi_dump_info.tmp_buf_k2h,
			(void *)psource_addr,
			dump_info->buffer_size - dump_info->write_offset);
		psource_addr = (uint8_t *)phys_to_virt(dump_info->phy_addr);
		memcpy((void *)(ipi_dump_info.tmp_buf_k2h + dump_info->buffer_size - dump_info->write_offset),
			(void *)psource_addr,
			dump_info->write_size - (dump_info->buffer_size - dump_info->write_offset));
		read_offset = dump_info->write_size - (dump_info->buffer_size - dump_info->write_offset);
	}

	*(uint64_t *)phys_to_virt(dump_info->phy_rp_addr) = read_offset;
	*pp_ipi_msg = (struct ipi_msg_t *)ipi_dump_info.tmp_buf_k2h;

	return 0;
}

static size_t virt_ipi_dma_msg_read(void __user *buf, size_t count)
{
	size_t copy_size = 0;
	struct adsp_ipi_event dump_info;
	int ret = 0;
	struct ipi_msg_t *p_ipi_msg = NULL;

	if (buf == NULL || count == 0) {
		pr_info("arg!! %p %zu, return", buf, count);
		return 0;
	}

	ret = wait_for_completion_interruptible(&ipi_dump_info.wait_ipi_completion);

	if (ret != 0) {
		pr_info("[VADSP dump]%s() wait_for_completion_interruptible ret:%d\n",
				__func__, ret);
		return -1;
	}

	memset(&dump_info, 0, sizeof(dump_info));
	ret = kfifo_get(&ipi_dump_info.vadsp_dump_queue, &dump_info);
	if (ret == 0) {
		pr_info("[VADSP dump]%s() kfifo is empty\n", __func__);
		return 0;
	}

	//copy data to tmp_buf_k2h buffer
	ret = hal_dma_data_convert(&dump_info, &p_ipi_msg);
	if (ret < 0) {
		pr_info("[VADSP dump]%s() hal_dma_data_convert return fail:%d\n", __func__, ret);
		return 0;
	}
	copy_size = sizeof(struct ipi_msg_t) +
		    p_ipi_msg->dma_info.data_size;

	if (copy_size != dump_info.write_size) {
		pr_info("[VADSP dump]%s() size mismatch! copy size:%lu -- write size %llu\n",
				__func__, copy_size, dump_info.write_size);
	}

	if (count < copy_size) {
		pr_notice("%zu < %zu + %u!! drop",
			  count,
			  sizeof(struct ipi_msg_t),
			  p_ipi_msg->dma_info.data_size);
		copy_size = 0;
	} else {
		ret = copy_to_user(
				 buf,
				 ipi_dump_info.tmp_buf_k2h,
				 copy_size);
		if (ret != 0)
			pr_info("%s retval %d", __func__, ret);
	}
	return copy_size;
}
static ssize_t vrit_ipi_read(
	struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
	return virt_ipi_dma_msg_read(buf, count);
}

const struct file_operations virt_ipi_fops = {
	.owner = THIS_MODULE,
	.open = virt_ipi_open,
	.read = vrit_ipi_read,
	.unlocked_ioctl = virt_ipi_ioctl,
#ifdef CONFIG_COMPAT
	.compat_ioctl = virt_ipi_compat_ioctl,
#endif
};

void virt_ipi_set_kctl(struct snd_kcontrol *kctl)
{
	pr_info("[%s][%d] kctl:%p\n", __func__, __LINE__, kctl);
	ipi.ipi_kctl = kctl;
}

void virt_ipi_clear_kctl(void)
{
	pr_info("[%s][%d]\n", __func__, __LINE__);
	ipi.ipi_kctl = NULL;
}

int virt_ipi_alloc_dram(struct device *dev)
{
	int type = SNDRV_DMA_TYPE_CONTINUOUS;
	struct snd_dma_buffer ipi_msg_dram_dmab = {0};
	struct snd_dma_buffer ipi_dma_dram_dmab = {0};
	struct snd_dma_buffer task_info_dram_dmab = {0};
	struct snd_dma_buffer ipi_dma_wb_dram_dmab = {0};
	struct snd_dma_buffer ipi_reg_dma_dram_dmab = {0};
	int ret = 0;

	ipi.ipi_msg_dram.size = MAX_IPI_MSG_BUF_SIZE;
	ipi.ipi_dma_dram.size = MAX_IPI_DMA_SIZE;
	ipi.ipi_dma_wb_dram.size = DMA_WB_BUFFER_SIZE;
	ipi.task_info_dram.size = sizeof(struct audio_task_info_t) * TASK_SCENE_SIZE;
	ipi.ipi_reg_dma_dram.size = sizeof(struct audio_ipi_reg_dma_t);

	ret = snd_dma_alloc_pages(type, dev, ipi.ipi_msg_dram.size, &ipi_msg_dram_dmab);
	if (ret < 0) {
		pr_info("[%s][%d] alloc fail ret:%d\n",
				__func__, __LINE__, ret);
		ret = -ENOMEM;
		goto on_exit;
	}
	ipi.ipi_msg_dram.phy_addr = ipi_msg_dram_dmab.addr;
	ipi.ipi_msg_dram.virt_addr = ipi_msg_dram_dmab.area;

	ret = snd_dma_alloc_pages(type, dev, ipi.ipi_dma_dram.size, &ipi_dma_dram_dmab);
	if (ret < 0) {
		pr_info("[%s][%d] ipi_dma_dram alloc fail ret:%d\n",
				__func__, __LINE__, ret);
		ret = -ENOMEM;
		goto on_exit;
	}
	ipi.ipi_dma_dram.phy_addr = ipi_dma_dram_dmab.addr;
	ipi.ipi_dma_dram.virt_addr = ipi_dma_dram_dmab.area;

	ret = snd_dma_alloc_pages(type, dev, ipi.task_info_dram.size, &task_info_dram_dmab);
	if (ret < 0) {
		pr_info("[%s][%d] task_info_dram alloc fail ret:%d\n",
				__func__, __LINE__, ret);
		ret = -ENOMEM;
		goto on_exit;
	}
	ipi.task_info_dram.phy_addr = task_info_dram_dmab.addr;
	ipi.task_info_dram.virt_addr = task_info_dram_dmab.area;

	ret = snd_dma_alloc_pages(type, dev, ipi.ipi_dma_wb_dram.size, &ipi_dma_wb_dram_dmab);
	if (ret < 0) {
		pr_info("[%s][%d] ipi_dma_wb_dram alloc fail ret:%d\n",
				__func__, __LINE__, ret);
		ret = -ENOMEM;
		goto on_exit;
	}
	ipi.ipi_dma_wb_dram.phy_addr = ipi_dma_wb_dram_dmab.addr;
	ipi.ipi_dma_wb_dram.virt_addr = ipi_dma_wb_dram_dmab.area;

	ret = snd_dma_alloc_pages(type, dev, ipi.ipi_reg_dma_dram.size, &ipi_reg_dma_dram_dmab);
	if (ret < 0) {
		pr_info("[%s][%d] ipi_reg_dma_dram alloc fail ret:%d\n",
				__func__, __LINE__, ret);
		ret = -ENOMEM;
		goto on_exit;
	}
	ipi.ipi_reg_dma_dram.phy_addr = ipi_reg_dma_dram_dmab.addr;
	ipi.ipi_reg_dma_dram.virt_addr = ipi_reg_dma_dram_dmab.area;
	pr_info("[%s][%d] ipi msg phy:%llx, virt:%p, dma phy:%llx, virt:%p\n",
			__func__, __LINE__,
			ipi.ipi_msg_dram.phy_addr, ipi.ipi_msg_dram.virt_addr,
			ipi.ipi_dma_dram.phy_addr, ipi.ipi_dma_dram.virt_addr);
	pr_info("[%s][%d] task phy:%llx, virt:%p, dam_wb phy:%llx, virt:%p\n",
			__func__, __LINE__,
			ipi.task_info_dram.phy_addr, ipi.task_info_dram.virt_addr,
			ipi.ipi_dma_wb_dram.phy_addr, ipi.ipi_dma_wb_dram.virt_addr);

	ipi_dump_info.tmp_buf_k2h = vmalloc(MAX_DSP_DMA_WRITE_SIZE);
	if (ipi_dump_info.tmp_buf_k2h == NULL) {
		ret = -ENOMEM;
		goto on_exit;
	}

	return ret;

on_exit:
	if (ipi_msg_dram_dmab.area) {
		snd_dma_free_pages(&ipi_msg_dram_dmab);
		ipi.ipi_msg_dram.phy_addr = 0;
		ipi.ipi_msg_dram.virt_addr = NULL;
	}

	if (ipi_dma_dram_dmab.area) {
		snd_dma_free_pages(&ipi_dma_dram_dmab);
		ipi.ipi_dma_dram.phy_addr = 0;
		ipi.ipi_dma_dram.virt_addr = NULL;
	}

	if (task_info_dram_dmab.area) {
		snd_dma_free_pages(&task_info_dram_dmab);
		ipi.task_info_dram.phy_addr = 0;
		ipi.task_info_dram.virt_addr = NULL;
	}

	if (ipi_dma_wb_dram_dmab.area) {
		snd_dma_free_pages(&ipi_dma_wb_dram_dmab);
		ipi.ipi_dma_wb_dram.phy_addr = 0;
		ipi.ipi_dma_wb_dram.virt_addr = NULL;
	}

	if (ipi_reg_dma_dram_dmab.area) {
		snd_dma_free_pages(&ipi_reg_dma_dram_dmab);
		ipi.ipi_reg_dma_dram.phy_addr = 0;
		ipi.ipi_reg_dma_dram.virt_addr = NULL;
	}

	return ret;
}

int create_virt_ipi_device(void)
{
	int err = 0;

	err = alloc_chrdev_region(&ipi.dev, 0, 1, virt_ipi_dev_name);
	if (err < 0) {
		pr_err("[%s][%d] Fail to alloc character region err(%d)\n",
		__func__, __LINE__, err);
		return err;
	}

	pr_info("[%s][%d] Alloc character device(%u) err(%d) => Init character device\n",
			__func__, __LINE__, ipi.dev, err);
	cdev_init(&ipi.cdev, &virt_ipi_fops);

	err = cdev_add(&ipi.cdev, ipi.dev, 1);
	if (err < 0) {
		pr_err("[%s][%d] Fail to add character device err(%d)\n", __func__, __LINE__, err);
		return err;
	}
	pr_info("[%s][%d] Add character device ret(%d)\n", __func__, __LINE__, err);

	ipi.ipi_class = class_create(virt_ipi_dev_name);
	if (IS_ERR(ipi.ipi_class)) {
		err = PTR_ERR(ipi.ipi_class);
		pr_err("[%s][%d] Fail to create class err(%d)\n", __func__, __LINE__, err);
		return err;
	}

	ipi.ipi_device = device_create(ipi.ipi_class, NULL, ipi.dev, NULL, virt_ipi_dev_name);
	if (IS_ERR(ipi.ipi_device)) {
		err = PTR_ERR(ipi.ipi_device);
		pr_info("[%s][%d] Fail to create device err(%d)\n", __func__, __LINE__, err);
		return err;
	}

	INIT_KFIFO(ipi_dump_info.vadsp_dump_queue);
	init_completion(&ipi_dump_info.wait_ipi_completion);

	return 0;
}

void virt_ipi_dma_msg_write(struct adsp_ipi_event *dump_info)
{
	int ret = 0;
	struct adsp_ipi_event tmp_dump_info;

	memcpy(&tmp_dump_info, dump_info, sizeof(struct adsp_ipi_event));
	ret = kfifo_put(&ipi_dump_info.vadsp_dump_queue, tmp_dump_info);
	if (ret == 0)
		pr_info("[VADSP dump]%s() kfifo full\n", __func__);
	else
		complete(&ipi_dump_info.wait_ipi_completion);
}
EXPORT_SYMBOL(virt_ipi_dma_msg_write);
