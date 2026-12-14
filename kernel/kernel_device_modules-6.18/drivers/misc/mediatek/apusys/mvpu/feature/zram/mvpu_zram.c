// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */
#include <linux/types.h>
#include <linux/kernel.h>
#include <linux/miscdevice.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/completion.h>
#include <linux/mutex.h>
#include <linux/rpmsg.h>
#include <linux/iommu.h>
#include <linux/highmem.h>
#include <linux/platform_device.h>

#include "apu.h"
#include "apu_mem_export.h"

#include "mvpu_zram.h"
#include "mvpu_zram_export.h"
#include "mvpu_decoder_v1.h"
#include "mvpu_plat.h"

#define MVPU_PE_NUM (64)

enum MVPU_ZRAM_BUFFER_NAME {
	CMD0_INFO,
	SUBCMD0_INFO,
	MVPU0_APB,
	MVPU0_KREG,
	MVPU0_DESC,
	MVPU0_MERGED_BUF,
	MVPU0_MPU,
	CMD1_INFO,
	SUBCMD1_INFO,
	MVPU1_APB,
	MVPU1_KREG,
	MVPU1_DESC,
	MVPU1_MERGED_BUF,
	MVPU1_MPU,
	RESERVED_SRC,
	RESERVED_DST,
	ARG_DST_COMPRESSED,
	MVPU_ZRAM_LAST
};

enum MVPU_ZRAM_IPI_TYPE {
	ZRAM_INIT,
	ZRAM_COMPRESS,
	ZRAM_DONE,
	ZRAM_EXCEPTION,
	ZRAM_BUSY,
};

struct mvpu_zram_buffer_va {
	void *buf_va[MVPU_ZRAM_LAST];
};

struct mvpu_zram_buffer_iova {
	uint32_t buf_iova[MVPU_ZRAM_LAST];
	uint32_t buf_size[MVPU_ZRAM_LAST];
} __packed;

struct st_zram_init_data {
	uint32_t type;
	uint32_t sys_buf_num;
	uint32_t arg_buf_num;
	struct mvpu_zram_buffer_iova buffer_iova;
};

struct st_zram_exec_data {
	uint32_t type;
	uint32_t page_num;
	uint32_t hard_limit;
	uint32_t boost_value;
	uint8_t  dual_core;
	uint8_t  buf_idx;
};

static struct st_zram_init_data zram_init_data;
static struct st_zram_exec_data zram_exec_data;
static struct mvpu_zram_buffer_va zram_buffer_va;
static struct mutex mvpu_zram_ipi_mtx;

struct mvpu_rpmsg_device {
	struct rpmsg_endpoint *ept;
	struct rpmsg_device *rpdev;
	struct completion ack;
};
static struct mvpu_rpmsg_device mvpu_zram_tx_rpm_dev;

static struct device *apu_dev;
bool mvpu_zram_init_ready, mvpu_zram_buffer_init_ready;

static struct mvpu_decoder_config decoder_config;
const struct mvpu_decoder_ops *decoder_ops;
static struct mvpu_decoder *decoder;
static struct mvpu_decoder_pattern *pattern;
static struct mvpu_decoder_job *job[MAX_CORE_NUM];
static struct mvpu_decoder_pattern_view pattern_view;
static struct mvpu_instance *instance;

uint32_t io_buf_size;
size_t page_num_arg_id;
size_t page_num_size;
size_t src_arg_id;
size_t dst_arg_id;
size_t dst_compressed_arg_id;
bool io_buf_busy[IO_BUF_LAST];
bool npu_pwr_is_on;
bool delay_pwr_off_is_skip;

/*
 * power off delay time
 * unit: ms
 */
#define MVPU_ZRAM_PWROFF_DELAY_MS (500)

static struct workqueue_struct *mvpu_zram_workq;
static struct delayed_work delay_pwroff_work;

static void delay_pwroff_work_func(struct work_struct *work)
{
	int ret;

	if (mutex_trylock(&mvpu_zram_ipi_mtx) == false) {
		pr_info("%s mutex_trylock failed, skip power off\n", __func__);
		delay_pwr_off_is_skip = true;
		return;
	}

	/* power off */
	ret = rpmsg_sendto(mvpu_zram_tx_rpm_dev.ept, NULL, 0, 1);
	if (ret && ret != -EOPNOTSUPP)
		pr_info("%s: rpmsg_sendto(power off) fail: %d\n", __func__, ret);
	else
		npu_pwr_is_on = false;

	mutex_unlock(&mvpu_zram_ipi_mtx);
}

static int delay_power_off_init(void)
{
	/* init delay worker for power off delay */
	INIT_DELAYED_WORK(&delay_pwroff_work, delay_pwroff_work_func);
	mvpu_zram_workq = alloc_ordered_workqueue("zram_delay_pwroff", WQ_MEM_RECLAIM);
	npu_pwr_is_on = false;

	return 0;
}

static int mvpu_zram_ipi_send(uint32_t type)
{
	int ret = 0, rpms_ret = 0, cancel_work_ret = 0, work_is_in_queue = 0;

	if (!mvpu_zram_tx_rpm_dev.ept)
		return -1;

	LOG_DBG("%s: type = %d", __func__, type);

	mutex_lock(&mvpu_zram_ipi_mtx);
	reinit_completion(&mvpu_zram_tx_rpm_dev.ack);

	if (npu_pwr_is_on) {
		cancel_work_ret = cancel_delayed_work_sync(&delay_pwroff_work);
		work_is_in_queue = delayed_work_pending(&delay_pwroff_work);
		if (cancel_work_ret == false || work_is_in_queue == true) {
			pr_info("%s: cancel delay_pwroff_work fail, cancel_work(%d), work_is_in_queue(%d)\n",
					__func__, cancel_work_ret, work_is_in_queue);
			if (delay_pwr_off_is_skip == false) {
				ret = -1;
				goto out;
			} else {
				delay_pwr_off_is_skip = false;
			}
		}
	} else {
		/* power on */
		rpms_ret = rpmsg_sendto(mvpu_zram_tx_rpm_dev.ept, NULL, 1, 0);
		if (rpms_ret && rpms_ret != -EOPNOTSUPP) {
			pr_info("%s: rpmsg_sendto(power on) fail(%d)\n", __func__, rpms_ret);
			ret = -1;
			goto out;
		} else {
			npu_pwr_is_on = true;
		}
	}

	if (type == ZRAM_INIT)
		rpms_ret = rpmsg_send(mvpu_zram_tx_rpm_dev.ept, &zram_init_data, sizeof(zram_init_data));
	else if (type == ZRAM_COMPRESS)
		rpms_ret = rpmsg_send(mvpu_zram_tx_rpm_dev.ept, &zram_exec_data, sizeof(zram_exec_data));

	if (rpms_ret) {
		pr_info("%s: rpmsg_send fail(%d)\n", __func__, rpms_ret);
		ret = rpms_ret;

		rpms_ret = rpmsg_sendto(mvpu_zram_tx_rpm_dev.ept, NULL, 0, 1);
		if (rpms_ret && rpms_ret != -EOPNOTSUPP)
			pr_info("%s: rpmsg_sendto(power off) fail(%d)\n", __func__, rpms_ret);
		else
			npu_pwr_is_on = false;

	}

out:
	mutex_unlock(&mvpu_zram_ipi_mtx);
	return ret;
}

static int mvpu_zram_rpmsg_tx_cb(struct rpmsg_device *rpdev, void *data,
		int len, void *priv, u32 src)
{
	uint32_t type = *(uint32_t *)data;
	int ret = 0, queue_work_ret = 0, work_is_in_queue = 0;
	enum IO_BUF_IDX buf_idx = 0;
	uint32_t page_num = 0;
	uint32_t io_offset = 0;
	uint32_t dst_compressed_offset = 0;

	LOG_DBG("Received IPI data: type=%d\n", type);

	if (type != ZRAM_INIT) {
		buf_idx = ((struct st_zram_exec_data *)data)->buf_idx;
		page_num = ((struct st_zram_exec_data *)data)->page_num;
		io_offset = (buf_idx >> 1) * io_buf_size/2;
		dst_compressed_offset = (buf_idx >> 1) * io_buf_size/PAGE_SIZE/2;
	}

	queue_work_ret = queue_delayed_work(
						mvpu_zram_workq,
						&delay_pwroff_work,
						msecs_to_jiffies(MVPU_ZRAM_PWROFF_DELAY_MS));
	work_is_in_queue = delayed_work_pending(&delay_pwroff_work);
	if (queue_work_ret == false || work_is_in_queue == false) {
		pr_info("queue_delayed_work failed, queue_work(%d), work_is_in_queue(%d), power off immediately\n",
				queue_work_ret, work_is_in_queue);
		mutex_lock(&mvpu_zram_ipi_mtx);
		/* power off */
		ret = rpmsg_sendto(mvpu_zram_tx_rpm_dev.ept, NULL, 0, 1);
		if (ret && ret != -EOPNOTSUPP)
			pr_info("%s: rpmsg_sendto(power off) fail: %d\n", __func__, ret);
		else
			npu_pwr_is_on = false;

		mutex_unlock(&mvpu_zram_ipi_mtx);
	}

	switch (type) {
	case ZRAM_INIT:
		LOG_DBG("%s: ZRAM_INIT %d\n", __func__, type);
		break;
	case ZRAM_COMPRESS:
		LOG_DBG("%s: ZRAM_COMPRESS %d\n", __func__, type);
		break;
	case ZRAM_DONE:
		LOG_DBG("%s: ZRAM_DONE %d\n", __func__, type);

		invalidate_kernel_vmap_range(
			(void *)((uint8_t *)zram_buffer_va.buf_va[RESERVED_DST] + io_offset),
			page_num * PAGE_SIZE);
		invalidate_kernel_vmap_range(
			(void *)((uint16_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED] + dst_compressed_offset),
			page_num * sizeof(uint32_t)/sizeof(uint16_t));
		instance->cb(0, (void *)((uint8_t *)zram_buffer_va.buf_va[RESERVED_DST] + io_offset),
			(uint16_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED] + dst_compressed_offset,
			NULL, page_num, buf_idx);
		io_buf_busy[buf_idx] = false;
		break;
	case ZRAM_EXCEPTION:
		pr_info("%s: ZRAM_EXCEPTION %d\n", __func__, type);
		instance->cb(1, (void *)((uint8_t *)zram_buffer_va.buf_va[RESERVED_DST] + io_offset),
			(uint16_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED] + dst_compressed_offset,
			NULL, page_num, buf_idx);
		io_buf_busy[buf_idx] = false;
		break;
	case ZRAM_BUSY:
		pr_info("%s: ZRAM_BUSY %d\n", __func__, type);
		instance->cb(-1, (void *)((uint8_t *)zram_buffer_va.buf_va[RESERVED_DST] + io_offset),
			(uint16_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED] + dst_compressed_offset,
			NULL, page_num, buf_idx);
		io_buf_busy[buf_idx] = false;
		break;
	default:
		break;
	}

	return 0;
}

static int mvpu_zram_rpmsg_tx_probe(struct rpmsg_device *rpdev)
{
	struct device *dev = &rpdev->dev;

	dev_info(dev, "%s: name=%s, src=%d\n",
		__func__, rpdev->id.name, rpdev->src);

	mvpu_zram_tx_rpm_dev.ept = rpdev->ept;
	mvpu_zram_tx_rpm_dev.rpdev = rpdev;

	if (of_property_read_u32(dev->of_node, "io-buf-sz", &io_buf_size) == 0)
		dev_info(dev, "%s: io_buf_size = 0x%x\n", __func__, io_buf_size);

	return 0;
}


static void mvpu_zram_rpmsg_remove(struct rpmsg_device *rpdev)
{
}

static const struct of_device_id mvpu_zram_tx_rpmsg_of_match[] = {
	{ .compatible = "mediatek,mvpu-zram-tx-rpmsg"},
	{},
};

static struct rpmsg_driver mvpu_zram_rpmsg_tx_drv = {
	.drv = {
		.name = "mvpu-zram-tx-rpmsg",
		.owner = THIS_MODULE,
		.of_match_table = mvpu_zram_tx_rpmsg_of_match,
	},
	.probe = mvpu_zram_rpmsg_tx_probe,
	.callback = mvpu_zram_rpmsg_tx_cb,
	.remove = mvpu_zram_rpmsg_remove,
};

static int mvpu_zram_allocate_buffer(uint32_t buf_idx, uint64_t *buf_size)
{
	int ret = 0;
	void *buf_va;
	dma_addr_t buf_iova;

	ret = apu_mem_page_len_alignment(*buf_size, buf_size);
	if (ret)
		pr_info("%s apu_mem_page_len_alignment return %d\n", __func__, ret);

	buf_va = dma_alloc_coherent(apu_dev, *buf_size, &buf_iova, GFP_KERNEL);
	if (buf_va == NULL || buf_iova == 0) {
		pr_info("%s: dma_alloc_coherent allocate zram buffer fail\n", __func__);
		return -ENOMEM;
	}
	memset(buf_va, 0, *buf_size);

	zram_buffer_va.buf_va[buf_idx] = buf_va;
	zram_init_data.buffer_iova.buf_iova[buf_idx] = (uint32_t) buf_iova;

	pr_info("buffer[%d] kernel va = 0x%p, iova = 0x%llx, buf_size 0x%llx\n", buf_idx, buf_va, buf_iova, *buf_size);
	return ret;
}

static int mvpu_zram_algo_init(const uint8_t *bin, size_t bin_size)
{
	int ret = 0;
	enum MVPU_DECODER_VERSION decoder_ver = MVPU_DECODER_VERSION_UNKNOWN;

	if (g_mvpu_platdata->sw_ver == MVPU_SW_VER_MVPU31) {
		decoder_ver = MVPU_DECODER_VERSION_MVPU31;
	} else {
		pr_info("Unsupported MVPU version, sw_ver = %d\n", g_mvpu_platdata->sw_ver);
		return -1;
	}

	decoder_config = (struct mvpu_decoder_config) {
		.dev = &mvpu_zram_tx_rpm_dev.rpdev->dev,
		.decoder_version = decoder_ver,
	};

	decoder_ops = mvpu_decoder_get_ops_v1(&decoder_config);
	if (!decoder_ops) {
		pr_info("failed to mvpu_decoder_get_ops_v1\n");
		return -1;
	}

	decoder = decoder_ops->create_decoder();
	if (!decoder) {
		pr_info("failed to create_decoder\n");
		return -1;
	}

	pattern = decoder_ops->create_pattern(decoder, bin, bin_size);
	if (!pattern) {
		pr_info("failed to create_pattern\n");
		return -1;
	}

	ret = decoder_ops->get_pattern_view(pattern, &pattern_view);
	if (ret) {
		pr_info("failed to get_pattern_view\n");
		return -1;
	}

	struct mvpu_decoder_system_buffer_info *system_buffer_infos
			 = kzalloc(sizeof(*system_buffer_infos) * pattern_view.system_buffer_requirement_num,
						GFP_KERNEL);

	// system buffer allocated with merged buffer
#define SYS_BUF_IDX 0
#define SYS_BUF_ALIGN 0x80
#define CMD_INFO_BUF_SIZE 0x980
#define ARG_BUF_ALIGN 0x1000
#define SUBCMD_INFO_SIZE 0x20
#define SUBCMD_NUM 0x2
#define MPU_SIZE 0x100
#define MPU_ALIGN 0x1000

	zram_init_data.sys_buf_num = (pattern_view.system_buffer_requirement_num + 2) * MAX_CORE_NUM;
	uint64_t sys_buf_size_total = 0;

	size_t *sys_buf_size_aligned
			 = kzalloc(sizeof(*sys_buf_size_aligned) * (pattern_view.system_buffer_requirement_num + 2),
						GFP_KERNEL);

	sys_buf_size_aligned[CMD0_INFO] = (CMD_INFO_BUF_SIZE + SYS_BUF_ALIGN - 1) & ~(SYS_BUF_ALIGN - 1);
	sys_buf_size_total += sys_buf_size_aligned[CMD0_INFO] * MAX_CORE_NUM;
	sys_buf_size_aligned[SUBCMD0_INFO]
		 = (SUBCMD_INFO_SIZE * SUBCMD_NUM * MAX_CORE_NUM + SYS_BUF_ALIGN - 1) & ~(SYS_BUF_ALIGN - 1);
	sys_buf_size_total += sys_buf_size_aligned[SUBCMD0_INFO] * MAX_CORE_NUM;
	for (size_t i = 0; i < pattern_view.system_buffer_requirement_num; i++) {
		size_t idx = i + 2;
		const struct mvpu_decoder_system_buffer_requirement *req = &pattern_view.system_buffer_requirement_v[i];

		sys_buf_size_aligned[idx] = (req->size + SYS_BUF_ALIGN - 1) & ~(SYS_BUF_ALIGN - 1);
		sys_buf_size_total += sys_buf_size_aligned[idx] * MAX_CORE_NUM;
		pr_info("%s: buffer_id[%zd], req_name %s, req_size(0x%08zx), req_align(0x%08zx), req_size_aligned(0x%08zx), sys_buf_size_total(0x%08llx)\n",
				__func__, req->buffer_id, req->name, req->size, req->align,
				sys_buf_size_aligned[idx], sys_buf_size_total);
	}

	mvpu_zram_allocate_buffer(SYS_BUF_IDX, &sys_buf_size_total);

	size_t sys_buf_size_offset = 0;
	uint32_t buf_idx = 0;

	for (uint8_t core_id = 0; core_id < MAX_CORE_NUM; core_id ++) {
		buf_idx = CMD0_INFO + core_id * CMD1_INFO ;
		// CMD_INFO
		zram_buffer_va.buf_va[buf_idx] = (uint32_t *)zram_buffer_va.buf_va[SYS_BUF_IDX]
										 + sys_buf_size_offset/sizeof(uint32_t);
		zram_init_data.buffer_iova.buf_iova[buf_idx] = zram_init_data.buffer_iova.buf_iova[SYS_BUF_IDX]
										 + sys_buf_size_offset;
		zram_init_data.buffer_iova.buf_size[buf_idx] = (uint32_t)CMD_INFO_BUF_SIZE;
		sys_buf_size_offset += sys_buf_size_aligned[CMD0_INFO];
		buf_idx++;

		// SUBCMD_INFO
		zram_buffer_va.buf_va[buf_idx] = (uint32_t *)zram_buffer_va.buf_va[SYS_BUF_IDX]
										 + sys_buf_size_offset/sizeof(uint32_t);
		zram_init_data.buffer_iova.buf_iova[buf_idx] = zram_init_data.buffer_iova.buf_iova[SYS_BUF_IDX]
										 + sys_buf_size_offset;
		zram_init_data.buffer_iova.buf_size[buf_idx] = (uint32_t)SUBCMD_INFO_SIZE * SUBCMD_NUM * MAX_CORE_NUM;
		sys_buf_size_offset += sys_buf_size_aligned[SUBCMD0_INFO];
		buf_idx++;

		for (size_t i = 0; i < pattern_view.system_buffer_requirement_num; i++) {
			size_t idx = i + 2;
			const struct mvpu_decoder_system_buffer_requirement *req
				 = &pattern_view.system_buffer_requirement_v[i];

			zram_buffer_va.buf_va[buf_idx] = (uint32_t *)zram_buffer_va.buf_va[SYS_BUF_IDX]
										 + sys_buf_size_offset/sizeof(uint32_t);
			zram_init_data.buffer_iova.buf_iova[buf_idx]
				= zram_init_data.buffer_iova.buf_iova[SYS_BUF_IDX] + sys_buf_size_offset;
			zram_init_data.buffer_iova.buf_size[buf_idx] = (uint32_t)req->size;
			system_buffer_infos[i] = (struct mvpu_decoder_system_buffer_info) {
				.buffer_id = req->buffer_id,
				.res = {
					.size = zram_init_data.buffer_iova.buf_size[buf_idx],
					.kva = zram_buffer_va.buf_va[buf_idx],
					.iova = zram_init_data.buffer_iova.buf_iova[buf_idx],
				},
			};
			pr_info("%s: buffer_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
					__func__, system_buffer_infos[i].buffer_id, system_buffer_infos[i].res.size,
					system_buffer_infos[i].res.kva, system_buffer_infos[i].res.iova);
			sys_buf_size_offset += sys_buf_size_aligned[idx];
			buf_idx++;
		}

		struct mvpu_decoder_system_buffer_info_set request_info_set = {
			.system_buffer_info_cnt = pattern_view.system_buffer_requirement_num,
			.system_buffer_info_v = system_buffer_infos,
		};

		ret = decoder_ops->create_job(pattern, &request_info_set, &job[core_id]);
		if (ret) {
			pr_info("failed to create job[%d]\n", core_id);
			goto EXIT_SYS;
		}
		sys_buf_size_offset = (sys_buf_size_offset + MPU_ALIGN - 1) & ~(MPU_ALIGN - 1);
	}

	size_t argument_buffer_num = 0;
	uint64_t io_buf_size_total = io_buf_size*2;
	// uint64_t io_buf_size_total = io_buf_size;
	uint64_t dst_compressed_size = io_buf_size/4096/2;
	uint64_t arg_buf_size_total = 0;

	for (size_t i = 0; i < pattern_view.argument_num; i++) {
		const struct mvpu_decoder_argument_info *argument_info = &pattern_view.argument_info_v[i];

		if (argument_info->argument_type == MVPU_DECODER_ARGUMENT_TYPE_IO_BUFFER) {
			pr_info("%s: type: IO_BUFFER, argument id[%zd], size(0x%08zx), name %s\n",
					__func__, argument_info->argument_id, argument_info->size, argument_info->name);
			if (!strcmp(argument_info->name, "src")) {
				pr_info("argument_info->name = src\n");
			} else if (!strcmp(argument_info->name, "dst")) {
				pr_info("argument_info->name = dst\n");
			} else if (!strcmp(argument_info->name, "dst_compressed_size")) {
				pr_info("argument_info->name = dst_compressed_size\n");
				arg_buf_size_total += (dst_compressed_size + (ARG_BUF_ALIGN-1)) & ~(ARG_BUF_ALIGN-1);
			}
			pr_info("arg_buf_size_total(0x%08llx)\n", arg_buf_size_total);
			argument_buffer_num++;
		} else if (argument_info->argument_type == MVPU_DECODER_ARGUMENT_TYPE_KERNEL_ARGUMENT) {
			pr_info("%s: type: KERNEL_ARGUMENT, argument id[%zd], size(0x%08zx), name %s\n",
					__func__, argument_info->argument_id, argument_info->size, argument_info->name);
			if (!strcmp(argument_info->name, "auto_suffix_name_0:src_page_num")) {
				page_num_arg_id = argument_info->argument_id;
				page_num_size = argument_info->size;
			}
		}
	}

	arg_buf_size_total += MPU_SIZE * MAX_CORE_NUM;
	pr_info("arg_buf_size_total(0x%08llx)\n", arg_buf_size_total);

	struct mvpu_decoder_argument_update_info *argument_update_info
				 = kzalloc(sizeof(*argument_update_info) * argument_buffer_num, GFP_KERNEL);
	struct mvpu_decoder_memory *decoder_memory
				= kzalloc(sizeof(*decoder_memory) * argument_buffer_num, GFP_KERNEL);
	size_t argument_buffer_index = 0;
	size_t arg_buf_size_offset = 0;

	// argument buffer for dst_compress
	mvpu_zram_allocate_buffer(RESERVED_SRC, &io_buf_size_total);
	// mvpu_zram_allocate_buffer(RESERVED_DST, &io_buf_size_total);
	mvpu_zram_allocate_buffer(ARG_DST_COMPRESSED, &arg_buf_size_total);

	for (size_t i = 0; i < pattern_view.argument_num; i++) {
		const struct mvpu_decoder_argument_info *argument_info = &pattern_view.argument_info_v[i];

		if (argument_info->argument_type == MVPU_DECODER_ARGUMENT_TYPE_IO_BUFFER) {
			pr_info("%s: type: IO_BUFFER, argument id[%zd], size(0x%08zx), name %s\n",
					__func__, argument_info->argument_id, argument_info->size, argument_info->name);

			if (!strcmp(argument_info->name, "src")) {
				buf_idx = RESERVED_SRC;
				src_arg_id = argument_info->argument_id;
				zram_buffer_va.buf_va[RESERVED_SRC]
					 = (uint32_t *)zram_buffer_va.buf_va[RESERVED_SRC];
				zram_init_data.buffer_iova.buf_iova[RESERVED_SRC]
					 = (uint32_t)zram_init_data.buffer_iova.buf_iova[RESERVED_SRC];
				zram_init_data.buffer_iova.buf_size[RESERVED_SRC] = (uint32_t)io_buf_size;
			} else if (!strcmp(argument_info->name, "dst")) {
				buf_idx = RESERVED_DST;
				dst_arg_id = argument_info->argument_id;
				zram_buffer_va.buf_va[RESERVED_DST]
				 = (uint32_t *)zram_buffer_va.buf_va[RESERVED_SRC] + io_buf_size/sizeof(uint32_t);
				zram_init_data.buffer_iova.buf_iova[RESERVED_DST]
					 = zram_init_data.buffer_iova.buf_iova[RESERVED_SRC] + io_buf_size;
				zram_init_data.buffer_iova.buf_size[RESERVED_DST] = (uint32_t)io_buf_size;
			} else if (!strcmp(argument_info->name, "dst_compressed_size")) {
				buf_idx = ARG_DST_COMPRESSED;
				dst_compressed_arg_id = argument_info->argument_id;
				zram_buffer_va.buf_va[ARG_DST_COMPRESSED]
					 = (uint32_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED]
					    + arg_buf_size_offset/sizeof(uint32_t);
				zram_init_data.buffer_iova.buf_iova[ARG_DST_COMPRESSED]
					 = zram_init_data.buffer_iova.buf_iova[ARG_DST_COMPRESSED]
					    + arg_buf_size_offset;
				zram_init_data.buffer_iova.buf_size[ARG_DST_COMPRESSED]
					 = (uint32_t)argument_info->size;
				arg_buf_size_offset += (argument_info->size + (ARG_BUF_ALIGN-1)) & ~(ARG_BUF_ALIGN-1);
			} else {
				pr_info("%s: error, argument name not found\n", __func__);
				goto EXIT_ALL;
			}

			decoder_memory[argument_buffer_index] = (struct mvpu_decoder_memory) {
				.size = zram_init_data.buffer_iova.buf_size[buf_idx],
				.kva = zram_buffer_va.buf_va[buf_idx],
				.iova = zram_init_data.buffer_iova.buf_iova[buf_idx],
			};

			argument_update_info[argument_buffer_index] = (struct mvpu_decoder_argument_update_info) {
				.argument_id = argument_info->argument_id,
				.data = &decoder_memory[argument_buffer_index],
			};

			pr_info("%s: argument_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
					__func__, argument_info->argument_id,
					((struct mvpu_decoder_memory *)(argument_update_info[i].data))->size,
					((struct mvpu_decoder_memory *)(argument_update_info[i].data))->kva,
					((struct mvpu_decoder_memory *)(argument_update_info[i].data))->iova);
			argument_buffer_index++;
		}
	}
	zram_init_data.arg_buf_num = argument_buffer_num;

	struct mvpu_decoder_argument_update_info_set argument_update_info_set = {
		.argument_update_info_cnt = argument_buffer_num,
		.argument_update_info_v = argument_update_info,
	};

	for (uint8_t core_id = 0; core_id < MAX_CORE_NUM; core_id ++) {
		ret = decoder_ops->update_argument(job[core_id], &argument_update_info_set);
		if (ret) {
			pr_info("job[%d] failed to update argument\n", core_id);
			goto EXIT_ALL;
		}
		// mpu buffer
		zram_buffer_va.buf_va[MVPU0_MPU + core_id * CMD1_INFO]
			 = (uint32_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED]
				+ (arg_buf_size_offset + MPU_ALIGN * core_id)/sizeof(uint32_t);
		zram_init_data.buffer_iova.buf_iova[MVPU0_MPU + core_id * CMD1_INFO]
			 = zram_init_data.buffer_iova.buf_iova[ARG_DST_COMPRESSED]
				+ arg_buf_size_offset + MPU_ALIGN * core_id;
		zram_init_data.buffer_iova.buf_size[MVPU0_MPU + core_id * CMD1_INFO] = (uint32_t)MPU_SIZE;
	}

EXIT_ALL:
	kfree(decoder_memory);
	kfree(argument_update_info);

EXIT_SYS:
	kfree(sys_buf_size_aligned);
	kfree(system_buffer_infos);

	return ret;
}

int mvpu_zram_buffer_init(struct mtk_apu *apu)
{
	pr_info("%s +\n", __func__);

	apu_dev = apu->dev;
	zram_init_data.type = ZRAM_INIT;
	zram_exec_data.type = ZRAM_COMPRESS;
	for (size_t i = 0; i < IO_BUF_LAST; i++)
		io_buf_busy[i] = false;

	mvpu_zram_buffer_init_ready = true;

	return 0;
}

static void *mvpu_comp_create(comp_cb_fn cb, void *batch_binary, unsigned int batch_binary_len)
{
	if (mvpu_zram_init_ready == false) {
		pr_info("%s: error! mvpu zram init is not ready\n", __func__);
		return NULL;
	}

	if (mvpu_zram_buffer_init_ready == false) {
		pr_info("%s: error! mvpu zram buffer init is not ready\n", __func__);
		return NULL;
	}

	if (!cb) {
		pr_info("%s: error! cb is empty\n", __func__);
		return NULL;
	}

	if (!instance) {
		instance = kmalloc(sizeof(*instance), GFP_KERNEL);
		if (!instance)
			return NULL;
	}

	if (instance->cb) {
		pr_info("%s: error! instance->cb has been registered\n", __func__);
		return NULL;
	}

	if (mvpu_zram_algo_init(batch_binary, batch_binary_len)) {
		pr_info("%s: mvpu_zram_algo_init fail\n", __func__);
		goto ERR;
	}

	if (mvpu_zram_ipi_send(ZRAM_INIT)) {
		pr_info("%s: mvpu_zram_ipi_send ZRAM_INIT fail\n", __func__);
		goto ERR;
	}

	instance->cb = cb;
	return (void *)instance;

ERR:
	kfree(instance);
	instance = NULL;
	return NULL;
}

static int mvpu_compress_page(void *mvpu_instance,
					   struct page *src_page[],
					   unsigned int page_num,
					   unsigned int hard_limit,
					   unsigned int boost_value,
					   bool dual_core,
					   enum IO_BUF_IDX buf_idx)
{
	int ret = 0;
	bool dual_core_mode = false;
	uint32_t io_offset = 0;
	uint32_t dst_compressed_offset = 0;
	bool ping_pong_mode = (buf_idx == IO_BUF_FULL) ? false : true;
	uint8_t is_second_half = 0;

	if ((struct mvpu_instance *)mvpu_instance != instance) {
		pr_info("%s: error! invalid instance\n", __func__);
		return -1;
	}

	if (!src_page) {
		pr_info("%s: error! src_page is NULL\n", __func__);
		return -1;
	}

	if (page_num > io_buf_size/PAGE_SIZE) {
		pr_info("%s: error! page_num %d is larger than %lu\n", __func__, page_num, io_buf_size/PAGE_SIZE);
		return -1;
	}

	if (ping_pong_mode && (page_num > io_buf_size/PAGE_SIZE/2)) {
		pr_info("%s: error! page_num %d is larger than %lu in ping_pong_mode (%d)\n",
			__func__, page_num, io_buf_size/PAGE_SIZE/2, ping_pong_mode);
		return -1;
	}

	LOG_DBG("%s: before buf_idx %d, busy %d\n", __func__, buf_idx, io_buf_busy[buf_idx]);

	if (io_buf_busy[buf_idx]) {
		pr_info("%s: error! buf_idx is busy\n", __func__);
		return -1;
	}

	io_buf_busy[buf_idx] = true;
	is_second_half = (ping_pong_mode) ? (buf_idx >> 1) : 0;

	LOG_DBG("%s: after buf_idx %d, busy %d\n", __func__, buf_idx, io_buf_busy[buf_idx]);

	if (ping_pong_mode) {
		io_offset = is_second_half * io_buf_size/2;
		dst_compressed_offset = is_second_half * io_buf_size/PAGE_SIZE/2;
	}

	LOG_DBG("%s: ping_pong_mode %d, is_second_half %d, io_offset 0x%x, dst_compressed_offset 0x%x\n",
			__func__, ping_pong_mode, is_second_half, io_offset, dst_compressed_offset);

	for (uint32_t page_idx = 0; page_idx < page_num; page_idx++) {
		if (!src_page[page_idx]) {
			pr_info("%s: error! src_page[%d] is NULL\n", __func__, page_idx);
			io_buf_busy[buf_idx] = false;
			return -1;
		}
		void *vaddr = kmap_local_page(src_page[page_idx]);

		memcpy((uint8_t *)zram_buffer_va.buf_va[RESERVED_SRC] + io_offset + page_idx * (size_t)PAGE_SIZE,
				vaddr, PAGE_SIZE);
		kunmap_local(vaddr);
	}

	flush_kernel_vmap_range((void *)((uint8_t *)zram_buffer_va.buf_va[RESERVED_SRC] + io_offset),
		page_num * PAGE_SIZE);

	uint32_t page_set_1 = page_num/MVPU_PE_NUM/MAX_CORE_NUM;
	uint32_t page_set_0 = page_num/MVPU_PE_NUM - page_set_1;
	uint32_t page_num_0 = 0, page_num_1 = 0;

	LOG_DBG("%s: page_set_0 %d, page_set_1 %d\n", __func__, page_set_0, page_set_1);

	if ((g_mvpu_platdata->core_num == MAX_CORE_NUM) && (dual_core) && (page_set_1 > 0)) {
		LOG_DBG("%s: use 2core to run\n", __func__);
		dual_core_mode = true;
		page_num_0 = page_set_0 * MVPU_PE_NUM;
		page_num_1 = page_num - page_num_0;
	} else {
		LOG_DBG("%s: use 1core to run\n", __func__);
		page_num_0 = page_num;
	}

	LOG_DBG("%s: page_num_0 %d, page_num_1 %d\n", __func__, page_num_0, page_num_1);

#define UPDATE_NUM 4
	struct mvpu_decoder_argument_update_info *argument_update_info
				= kzalloc(sizeof(*argument_update_info) * UPDATE_NUM, GFP_KERNEL);
	struct mvpu_decoder_memory *decoder_memory = kzalloc(sizeof(*decoder_memory) * UPDATE_NUM, GFP_KERNEL);

	uint8_t arg_idx = 0;

	// src
	decoder_memory[arg_idx] = (struct mvpu_decoder_memory) {
		.size = page_num_0 * (size_t)PAGE_SIZE,
		.kva  = (uint8_t *)zram_buffer_va.buf_va[RESERVED_SRC]    + io_offset,
		.iova = zram_init_data.buffer_iova.buf_iova[RESERVED_SRC] + io_offset,
	};
	argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
		.argument_id = src_arg_id,
		.data = &decoder_memory[arg_idx],
	};
	LOG_DBG("%s: update src argument_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
			__func__,
			argument_update_info[arg_idx].argument_id,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->size,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->kva,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->iova);
	arg_idx++;

	// dst
	decoder_memory[arg_idx] = (struct mvpu_decoder_memory) {
		.size = page_num_0 * (size_t)PAGE_SIZE,
		.kva  = (uint8_t *)zram_buffer_va.buf_va[RESERVED_DST]    + io_offset,
		.iova = zram_init_data.buffer_iova.buf_iova[RESERVED_DST] + io_offset,
	};
	argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
		.argument_id = dst_arg_id,
		.data = &decoder_memory[arg_idx],
	};
	LOG_DBG("%s: update dst argument_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
			__func__,
			argument_update_info[arg_idx].argument_id,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->size,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->kva,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->iova);
	arg_idx++;

	// compress_dst
	decoder_memory[arg_idx] = (struct mvpu_decoder_memory) {
		.size = page_num_0 * sizeof(uint32_t)/sizeof(uint16_t),
		.kva  = (uint16_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED] +
				dst_compressed_offset,
		.iova = zram_init_data.buffer_iova.buf_iova[ARG_DST_COMPRESSED] +
				dst_compressed_offset * sizeof(uint32_t)/sizeof(uint16_t),
	};
	argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
		.argument_id = dst_compressed_arg_id,
		.data = &decoder_memory[arg_idx],
	};
	LOG_DBG("%s: update compress_dst argument_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
			__func__,
			argument_update_info[arg_idx].argument_id,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->size,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->kva,
			((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->iova);
	arg_idx++;

	struct mvpu_decoder_argument_value decoder_argument_value = {
		.size = page_num_size,
		.value_addr = &page_num_0,
	};
	argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
		.argument_id = page_num_arg_id,
		.data = &decoder_argument_value,
	};
	arg_idx++;

	struct mvpu_decoder_argument_update_info_set argument_update_info_set = {
		 .argument_update_info_cnt = arg_idx,
		 .argument_update_info_v = argument_update_info,
	};

	ret = decoder_ops->update_argument(job[0], &argument_update_info_set);
	if (ret) {
		pr_info("failed to update_argument\n");
		goto ERR;
	}

	if (dual_core_mode) {
		arg_idx = 0;
		// src
		decoder_memory[arg_idx] = (struct mvpu_decoder_memory) {
			.size = page_num_1 * (size_t)PAGE_SIZE,
			.kva  = (uint8_t *)zram_buffer_va.buf_va[RESERVED_SRC]    + io_offset +
					page_num_0 * (size_t)PAGE_SIZE,
			.iova = zram_init_data.buffer_iova.buf_iova[RESERVED_SRC] + io_offset +
					page_num_0 * (size_t)PAGE_SIZE,
		};
		argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
			.argument_id = src_arg_id,
			.data = &decoder_memory[arg_idx],
		};
		LOG_DBG("%s: update src argument_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
				__func__,
				argument_update_info[arg_idx].argument_id,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->size,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->kva,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->iova);
		arg_idx++;

		// dst
		decoder_memory[arg_idx] = (struct mvpu_decoder_memory) {
			.size = page_num_1 * (size_t)PAGE_SIZE,
			.kva  = (uint8_t *)zram_buffer_va.buf_va[RESERVED_DST]    + io_offset +
					page_num_0 * (size_t)PAGE_SIZE,
			.iova = zram_init_data.buffer_iova.buf_iova[RESERVED_DST] + io_offset +
					page_num_0 * (size_t)PAGE_SIZE,
		};
		argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
			.argument_id = dst_arg_id,
			.data = &decoder_memory[arg_idx],
		};
		LOG_DBG("%s: update dst argument_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
				__func__,
				argument_update_info[arg_idx].argument_id,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->size,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->kva,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->iova);
		arg_idx++;

		// compress_dst
		decoder_memory[arg_idx] = (struct mvpu_decoder_memory) {
			.size = page_num_1 * sizeof(uint32_t)/sizeof(uint16_t),
			.kva  = (uint16_t *)zram_buffer_va.buf_va[ARG_DST_COMPRESSED] +
					dst_compressed_offset + page_num_0,
			.iova = zram_init_data.buffer_iova.buf_iova[ARG_DST_COMPRESSED] +
					(dst_compressed_offset + page_num_0) * sizeof(uint32_t)/sizeof(uint16_t),
		};
		argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
			.argument_id = dst_compressed_arg_id,
			.data = &decoder_memory[arg_idx],
		};
		LOG_DBG("%s: update compress_dst argument_id[%zd], size(0x%08zx), kva(0x%p), iova(0x%llx)\n",
				__func__,
				argument_update_info[arg_idx].argument_id,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->size,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->kva,
				((struct mvpu_decoder_memory *)(argument_update_info[arg_idx].data))->iova);
		arg_idx++;

		// page_num
		decoder_argument_value.size = page_num_size;
		decoder_argument_value.value_addr = &page_num_1;
		argument_update_info[arg_idx] = (struct mvpu_decoder_argument_update_info) {
			.argument_id = page_num_arg_id,
			.data = &decoder_argument_value,
		};
		arg_idx++;

		argument_update_info_set.argument_update_info_cnt = arg_idx;
		argument_update_info_set.argument_update_info_v = argument_update_info;

		ret = decoder_ops->update_argument(job[1], &argument_update_info_set);
		if (ret) {
			pr_info("failed to update_argument\n");
			goto ERR;
		}
	}

	LOG_DBG("%s page_num_arg_id %zd, page_num %d, hard_limit %d, boost_value %d, dual_core %d, dual_core_mode %d\n",
			__func__, page_num_arg_id, page_num, hard_limit, boost_value, dual_core, dual_core_mode);
	zram_exec_data.hard_limit  = hard_limit;
	zram_exec_data.page_num    = page_num;
	zram_exec_data.boost_value = boost_value;
	zram_exec_data.dual_core   = dual_core_mode;
	zram_exec_data.buf_idx     = buf_idx;

	ret = apu_in_use(APU_IPI_MVPU_ZRAM_TX);
	if (ret != 0) {
		pr_info_ratelimited("%s: npu uP busy(%d), fallback to cpu mode\n", __func__, ret);
		ret = -EBUSY;
		goto ERR;
	}

	ret = mvpu_zram_ipi_send(ZRAM_COMPRESS);
	if (ret != 0) {
		pr_info("%s: mvpu_zram_ipi_send fail(%d), fallback to cpu mode\n", __func__, ret);
		ret = -1;
		goto ERR;
	}

	goto RET;

ERR:
	io_buf_busy[buf_idx] = false;

RET:
	kfree(decoder_memory);
	kfree(argument_update_info);

	return ret;
}

static void mvpu_comp_destroy(void *mvpu_instance)
{
	if ((struct mvpu_instance *)mvpu_instance != instance) {
		pr_info("%s: error! invalid instance\n", __func__);
		return;
	}

	if (instance) {
		instance->cb = NULL;
		kfree(instance);
		instance = NULL;
	}
}

/* Platform device for registering with mtk_zram */
static struct platform_device *mvpu_compress_pdev;

/* Platform device data */
static struct mvpu_compress_pdata mvpu_pdata = {
	.owner = THIS_MODULE,
	.ops = {
		.create = mvpu_comp_create,
		.compress_page = mvpu_compress_page,
		.destroy = mvpu_comp_destroy,
	},
};

int mvpu_zram_init(void)
{
	int ret;

	pr_info("%s +\n", __func__);

	init_completion(&mvpu_zram_tx_rpm_dev.ack);
	mutex_init(&mvpu_zram_ipi_mtx);

	ret = register_rpmsg_driver(&mvpu_zram_rpmsg_tx_drv);
	if (ret)
		pr_info("failed to register mvpu zram tx rpmsg\n");

	delay_power_off_init();

	mvpu_zram_init_ready = true;

	/* Register platform device with mtk_zram */
	mvpu_compress_pdev = platform_device_alloc(MVPU_COMPRESS_DRV_NAME, -1);
	if (!mvpu_compress_pdev) {
		pr_err("mvpu_zram: Failed to allocate platform device\n");
		return -ENOMEM;
	}

	ret = platform_device_add_data(mvpu_compress_pdev,
				       &mvpu_pdata,
				       sizeof(mvpu_pdata));
	if (ret) {
		pr_err("mvpu_zram: Failed to add platform data: %d\n", ret);
		platform_device_put(mvpu_compress_pdev);
		mvpu_compress_pdev = NULL;
		return ret;
	}

	ret = platform_device_add(mvpu_compress_pdev);
	if (ret) {
		pr_err("mvpu_zram: Failed to add platform device: %d\n", ret);
		platform_device_put(mvpu_compress_pdev);
		mvpu_compress_pdev = NULL;
		return ret;
	}

	pr_info("mvpu_zram: Platform device registered with mtk_zram\n");
	return 0;
}

static __maybe_unused void mvpu_zram_deinit(void)
{
	/* Unregister platform device */
	if (mvpu_compress_pdev) {
		platform_device_unregister(mvpu_compress_pdev);
		mvpu_compress_pdev = NULL;
		pr_info("mvpu_zram: Platform device unregistered\n");
	}

	unregister_rpmsg_driver(&mvpu_zram_rpmsg_tx_drv);
	mutex_destroy(&mvpu_zram_ipi_mtx);
}
