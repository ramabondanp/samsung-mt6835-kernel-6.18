// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virtio-snd: Virtio sound device
 * Copyright (C) 2021 OpenSynergy GmbH
 */
#include <sound/pcm_params.h>

#include "virtio_card.h"

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/ktime.h>
#include <linux/timekeeping.h>
#include "virt_utils.h"
#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
#include <linux/hrtimer.h>
#include <linux/workqueue.h>
#include <linux/sched.h>
#include <uapi/linux/sched/types.h>
#endif
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
#include "virt_adsp.h"
#include "virt_ipi.h"
#endif

#define MAX_NID_NUM 128
void __iomem *memif_cur_addrs[MAX_NID_NUM] = { 0 };
void __iomem *memif_base_addrs[MAX_NID_NUM] = { 0 };
void __iomem *memif_cur_addrs_msb[MAX_NID_NUM] = { 0 };
void __iomem *memif_base_addrs_msb[MAX_NID_NUM] = { 0 };

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
#include <linux/io.h>
#include <linux/of.h>
#include "../soc/mediatek/common/mtk-sram-manager.h"
#include "../soc/mediatek/common/mtk-mmap-ion.h"
#include "mt6995-reg.h"
#include "audio_task.h"
#endif

#define KTV_LPBK_DL_MEMIF 2    //MT6995_MEMIF_DL2

#if !IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
/* timeout setting value is for yocto checking, android update alive time should be more frequently */
#define UPDATE_ALIVE_TIME_MULTIPLIER 5
unsigned int androidAliveTimeoutMs;
#endif

/*
 * I/O messages lifetime
 * ---------------------
 *
 * Allocation:
 *   Messages are initially allocated in the ops->hw_params() after the size and
 *   number of periods have been successfully negotiated.
 *
 * Freeing:
 *   Messages can be safely freed after the queue has been successfully flushed
 *   (RELEASE command in the ops->sync_stop()) and the ops->hw_free() has been
 *   called.
 *
 *   When the substream stops, the ops->sync_stop() waits until the device has
 *   completed all pending messages. This wait can be interrupted either by a
 *   signal or due to a timeout. In this case, the device can still access
 *   messages even after calling ops->hw_free(). It can also issue an interrupt,
 *   and the interrupt handler will also try to access message structures.
 *
 *   Therefore, freeing of already allocated messages occurs:
 *
 *   - in ops->hw_params(), if this operator was called several times in a row,
 *     or if ops->hw_free() failed to free messages previously;
 *
 *   - in ops->hw_free(), if the queue has been successfully flushed;
 *
 *   - in dev->release().
 */

/* Map for converting ALSA format to VirtIO format. */
struct virtsnd_a2v_format {
	snd_pcm_format_t alsa_bit;
	unsigned int vio_bit;
};

static const struct virtsnd_a2v_format g_a2v_format_map[] = {
	{ SNDRV_PCM_FORMAT_IMA_ADPCM, VIRTIO_SND_PCM_FMT_IMA_ADPCM },
	{ SNDRV_PCM_FORMAT_MU_LAW, VIRTIO_SND_PCM_FMT_MU_LAW },
	{ SNDRV_PCM_FORMAT_A_LAW, VIRTIO_SND_PCM_FMT_A_LAW },
	{ SNDRV_PCM_FORMAT_S8, VIRTIO_SND_PCM_FMT_S8 },
	{ SNDRV_PCM_FORMAT_U8, VIRTIO_SND_PCM_FMT_U8 },
	{ SNDRV_PCM_FORMAT_S16_LE, VIRTIO_SND_PCM_FMT_S16 },
	{ SNDRV_PCM_FORMAT_U16_LE, VIRTIO_SND_PCM_FMT_U16 },
	{ SNDRV_PCM_FORMAT_S18_3LE, VIRTIO_SND_PCM_FMT_S18_3 },
	{ SNDRV_PCM_FORMAT_U18_3LE, VIRTIO_SND_PCM_FMT_U18_3 },
	{ SNDRV_PCM_FORMAT_S20_3LE, VIRTIO_SND_PCM_FMT_S20_3 },
	{ SNDRV_PCM_FORMAT_U20_3LE, VIRTIO_SND_PCM_FMT_U20_3 },
	{ SNDRV_PCM_FORMAT_S24_3LE, VIRTIO_SND_PCM_FMT_S24_3 },
	{ SNDRV_PCM_FORMAT_U24_3LE, VIRTIO_SND_PCM_FMT_U24_3 },
	{ SNDRV_PCM_FORMAT_S20_LE, VIRTIO_SND_PCM_FMT_S20 },
	{ SNDRV_PCM_FORMAT_U20_LE, VIRTIO_SND_PCM_FMT_U20 },
	{ SNDRV_PCM_FORMAT_S24_LE, VIRTIO_SND_PCM_FMT_S24 },
	{ SNDRV_PCM_FORMAT_U24_LE, VIRTIO_SND_PCM_FMT_U24 },
	{ SNDRV_PCM_FORMAT_S32_LE, VIRTIO_SND_PCM_FMT_S32 },
	{ SNDRV_PCM_FORMAT_U32_LE, VIRTIO_SND_PCM_FMT_U32 },
	{ SNDRV_PCM_FORMAT_FLOAT_LE, VIRTIO_SND_PCM_FMT_FLOAT },
	{ SNDRV_PCM_FORMAT_FLOAT64_LE, VIRTIO_SND_PCM_FMT_FLOAT64 },
	{ SNDRV_PCM_FORMAT_DSD_U8, VIRTIO_SND_PCM_FMT_DSD_U8 },
	{ SNDRV_PCM_FORMAT_DSD_U16_LE, VIRTIO_SND_PCM_FMT_DSD_U16 },
	{ SNDRV_PCM_FORMAT_DSD_U32_LE, VIRTIO_SND_PCM_FMT_DSD_U32 },
	{ SNDRV_PCM_FORMAT_IEC958_SUBFRAME_LE,
	  VIRTIO_SND_PCM_FMT_IEC958_SUBFRAME }
};

/* Map for converting ALSA frame rate to VirtIO frame rate. */
struct virtsnd_a2v_rate {
	unsigned int rate;
	unsigned int vio_bit;
};

static const struct virtsnd_a2v_rate g_a2v_rate_map[] = {
	{ 5512, VIRTIO_SND_PCM_RATE_5512 },
	{ 8000, VIRTIO_SND_PCM_RATE_8000 },
	{ 11025, VIRTIO_SND_PCM_RATE_11025 },
	{ 16000, VIRTIO_SND_PCM_RATE_16000 },
	{ 22050, VIRTIO_SND_PCM_RATE_22050 },
	{ 32000, VIRTIO_SND_PCM_RATE_32000 },
	{ 44100, VIRTIO_SND_PCM_RATE_44100 },
	{ 48000, VIRTIO_SND_PCM_RATE_48000 },
	{ 64000, VIRTIO_SND_PCM_RATE_64000 },
	{ 88200, VIRTIO_SND_PCM_RATE_88200 },
	{ 96000, VIRTIO_SND_PCM_RATE_96000 },
	{ 176400, VIRTIO_SND_PCM_RATE_176400 },
	{ 192000, VIRTIO_SND_PCM_RATE_192000 }
};

#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
uint64_t timer_intr_cnt[MT6995_MEMIF_NUM] = {0};
static void timer_work_function(struct kthread_work *work)
{
	struct virtio_pcm_substream *vss = container_of(work, struct virtio_pcm_substream, timer_work);
	uint64_t start_time = 0;
	uint64_t end_time = 0;

	start_time = get_time_ns();
	if (vss->substream != NULL) {
		snd_pcm_period_elapsed(vss->substream);
		end_time = get_time_ns();

		if (is_memif_node(vss->nid)) {
			timer_intr_cnt[vss->nid]++;
			virtsnd_mbrain_write_noise_data(1, vss->nid, VIRTSND_TIMER_WORK_FUNCTION,
					start_time, end_time, timer_intr_cnt[vss->nid]);
		}
	} else
		pr_info("%s() vss->substream == NULL\n", __func__);
}
#endif

static int virtsnd_pcm_sync_stop(struct snd_pcm_substream *substream);

/**
 * virtsnd_pcm_open() - Open the PCM substream.
 * @substream: Kernel ALSA substream.
 *
 * Context: Process context.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_pcm_open(struct snd_pcm_substream *substream)
{
	struct virtio_pcm *vpcm = snd_pcm_substream_chip(substream);
	struct virtio_pcm_stream *vs = &vpcm->streams[substream->stream];
	struct virtio_pcm_substream *vss = vs->substreams[substream->number];
	int ret = 0;
	uint64_t start_time = 0;
	uint64_t end_time = 0;
#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	struct virtio_snd *snd = vss->snd;
	const struct mtk_base_memif_data *memif_data = vpcm->data;
	int reg_ofs_base_lower32 = 0;
	int reg_ofs_base_upper32 = 0;
	int reg_ofs_cur_lower32 = 0;
	int reg_ofs_cur_upper32 = 0;
	int pcm_id = substream->pcm->device;
	int task_id = 0;

	start_time = get_time_ns();
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	task_id = get_taskid_by_nid(vss->nid);
	if (task_id > 0)
		virtio_adsp_reset_pointer(task_id);

	pr_debug("%s() pcm_id:%d, direction:%d task_id:%d, nid:%d\n",
			__func__, pcm_id, vss->direction, get_taskid_by_nid(pcm_id), vss->nid);

	if (is_hostless_node(pcm_id) || is_dsp_node(pcm_id) || is_adsp_memif(vss->direction, pcm_id))
		goto skip_memif_ioremap;
#endif

	if (memif_data != NULL) {
		reg_ofs_base_lower32 = snd->res.start + memif_data->reg_ofs_base;
		reg_ofs_base_upper32 = snd->res.start + memif_data->reg_ofs_base_msb;
		reg_ofs_cur_lower32 = snd->res.start + memif_data->reg_ofs_cur;
		reg_ofs_cur_upper32 = snd->res.start + memif_data->reg_ofs_cur_msb;
		if (memif_cur_addrs[vss->nid] == NULL)
			memif_cur_addrs[vss->nid] = ioremap(reg_ofs_cur_lower32,
				sizeof(*memif_cur_addrs[vss->nid]));

		if (memif_cur_addrs_msb[vss->nid] == NULL)
			memif_cur_addrs_msb[vss->nid] = ioremap(reg_ofs_cur_upper32,
				sizeof(*memif_cur_addrs_msb[vss->nid]));

		if (memif_base_addrs[vss->nid] == NULL)
			memif_base_addrs[vss->nid] = ioremap(reg_ofs_base_lower32,
				sizeof(*memif_base_addrs[vss->nid]));

		if (memif_base_addrs_msb[vss->nid] == NULL)
			memif_base_addrs_msb[vss->nid] = ioremap(reg_ofs_base_upper32,
				sizeof(*memif_base_addrs_msb[vss->nid]));

		if (!memif_cur_addrs[vss->nid] || !memif_base_addrs[vss->nid]
			|| !memif_cur_addrs_msb[vss->nid] || !memif_base_addrs_msb[vss->nid]) {
			pr_info("%s() pcm %d, ioremap failed! cur_addrs:%p, base_addrs:%p, cur_addrs_msb:%p, base_addrs_msb:%p\n",
				__func__, vss->nid, memif_cur_addrs[vss->nid], memif_base_addrs[vss->nid],
				memif_cur_addrs_msb[vss->nid], memif_base_addrs_msb[vss->nid]);
			return -ENOMEM;
		}
	}
#if !IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
	/* get timeoutMs for android alive check */
	androidAliveTimeoutMs = virtsnd_get_android_alive_timeoutMs(vss->snd);
#endif
#endif

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
skip_memif_ioremap:
#endif
	substream->runtime->hw = vss->hw;
	substream->private_data = vss;
	ret = snd_pcm_hw_constraint_integer(substream->runtime,
					  SNDRV_PCM_HW_PARAM_PERIODS);
	if (ret < 0)
		pr_debug("snd_pcm_hw_constraint_integer failed\n");

	vss->stopped = !!virtsnd_pcm_msg_pending_num(vss);
	vss->suspended = false;


	/*
	 * If the substream has already been used, then the I/O queue may be in
	 * an invalid state. Just in case, we do a check and try to return the
	 * queue to its original state, if necessary.
	 */
	ret = virtsnd_pcm_sync_stop(substream);
	end_time = get_time_ns();
	virtsnd_mbrain_write_latency_data(vss->nid, VIRTSND_PCM_OPEN,
			start_time, end_time, 0 , 0);
	pr_debug("[VADSP]%s() nid:%d -\n", __func__, vss->nid);
	return ret;
}

/**
 * virtsnd_pcm_close() - Close the PCM substream.
 * @substream: Kernel ALSA substream.
 *
 * Context: Process context.
 * Return: 0.
 */
static int virtsnd_pcm_close(struct snd_pcm_substream *substream)
{
	pr_debug("%s()\n ", __func__);
	return 0;
}

/**
 * virtsnd_pcm_dev_set_params() - Set the parameters of the PCM substream on
 *                                the device side.
 * @vss: VirtIO PCM substream.
 * @buffer_bytes: Size of the hardware buffer.
 * @period_bytes: Size of the hardware period.
 * @channels: Selected number of channels.
 * @format: Selected sample format (SNDRV_PCM_FORMAT_XXX).
 * @rate: Selected frame rate.
 *
 * Context: Any context that permits to sleep.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_pcm_dev_set_params(struct virtio_pcm_substream *vss,
				      unsigned int buffer_bytes,
				      unsigned int period_bytes,
				      unsigned int channels,
				      snd_pcm_format_t format,
				      unsigned int rate)
{
	struct virtio_snd_msg *msg;
	struct virtio_snd_pcm_set_params *request;
	unsigned int i;
	int vformat = -1;
	int vrate = -1;

	for (i = 0; i < ARRAY_SIZE(g_a2v_format_map); ++i)
		if (g_a2v_format_map[i].alsa_bit == format) {
			vformat = g_a2v_format_map[i].vio_bit;

			break;
		}

	for (i = 0; i < ARRAY_SIZE(g_a2v_rate_map); ++i)
		if (g_a2v_rate_map[i].rate == rate) {
			vrate = g_a2v_rate_map[i].vio_bit;

			break;
		}

	if (vformat == -1 || vrate == -1)
		return -EINVAL;

	msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_SET_PARAMS,
					GFP_KERNEL);
	if (!msg)
		return -ENOMEM;

	request = virtsnd_ctl_msg_request(msg);
	request->buffer_bytes = cpu_to_le32(buffer_bytes);
	request->period_bytes = cpu_to_le32(period_bytes);
	request->channels = channels;
	request->format = vformat;
	request->rate = vrate;

	if (vss->features & (1U << VIRTIO_SND_PCM_F_MSG_POLLING))
		request->features |=
			cpu_to_le32(1U << VIRTIO_SND_PCM_F_MSG_POLLING);

	if (vss->features & (1U << VIRTIO_SND_PCM_F_EVT_XRUNS))
		request->features |=
			cpu_to_le32(1U << VIRTIO_SND_PCM_F_EVT_XRUNS);
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	 pr_debug("[VADSP] %s() nid:%d features:0x%x, is_adsp_memif:%d\n",
			__func__, vss->nid, request->features, is_adsp_memif(vss->direction, vss->nid));

	if (is_adsp_memif(vss->direction, vss->nid)) {
		request->features |= cpu_to_le32(1U << VIRTIO_SND_PCM_F_NO_IRQ_PERIOD_WAKEUP);
		pr_debug("[VADSP] %s() features:0x%x", __func__, request->features);
	}
#endif

	return virtsnd_ctl_msg_send_sync(vss->snd, msg);
}
#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
int virtsnd_mtk_memif_set_addr(struct virtio_snd *snd, int pcm_id,
		       unsigned char *dma_area,
		       dma_addr_t dma_addr,
		       size_t dma_bytes);
static void virtsnd_sram_control_work(struct work_struct *work)
{
	struct virtio_snd *snd =
		container_of(work, struct virtio_snd, sram_reg_control);

	int rc = 0;
	struct virtio_snd_ctl_info *kinfo;
	unsigned int type;
	unsigned int count;
	struct virtio_snd_msg *msg;
	struct virtio_snd_ctl_hdr *hdr;
	struct virtio_snd_ctl_value *kvalue;
	size_t request_size = sizeof(*hdr) + sizeof(*kvalue);
	size_t response_size = sizeof(struct virtio_snd_hdr);

	rc = virtsnd_info_find_by_name(snd, "sram_mode",
			&kinfo);
	if (rc < 0){
		dev_info(&snd->vdev->dev, "get sram_mode info failed: %d\n", rc);
		snd->result = rc;
		return;
	}

	type = le32_to_cpu(kinfo->type);
	count = le32_to_cpu(kinfo->count);

	msg = virtsnd_ctl_msg_alloc(request_size, response_size, GFP_KERNEL);
	if (!msg){
		snd->result = -ENOMEM;
		return;
	}

	hdr = virtsnd_ctl_msg_request(msg);
	hdr->hdr.code = cpu_to_le32(VIRTIO_SND_R_CTL_WRITE);
	hdr->control_id = cpu_to_le32(kinfo->index);

	kvalue = (void *)((u8 *)hdr + sizeof(*hdr));
	kvalue->value.bytes[0] = (u8)snd->sram_mode;

	rc = virtsnd_ctl_msg_send_sync(snd, msg);

	snd->result = rc;
}

#endif

static int virtsnd_pcm_hw_params_msg_send_sync(
		struct snd_pcm_substream *substream,
		struct snd_pcm_hw_params *hw_params)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_device *vdev = vss->snd->vdev;
	int rc;

	pr_debug("[VADSP] %s()nid:%d +\n", __func__, vss->nid);

	if (virtsnd_pcm_msg_pending_num(vss)) {
		dev_info(&vdev->dev, "%s() SID %u: invalid I/O queue state\n",
			__func__, vss->sid);
		return -EBADFD;
	}

	rc = virtsnd_pcm_dev_set_params(vss, params_buffer_bytes(hw_params),
					params_period_bytes(hw_params),
					params_channels(hw_params),
					params_format(hw_params),
					params_rate(hw_params));
	pr_debug("[VADSP] %s()nid:%d buffer_size:%u, period_size:%u, ch:%u, rate:%u, bit:%u\n", __func__,
			vss->nid, params_buffer_size(hw_params), params_period_size(hw_params),
			params_channels(hw_params), params_rate(hw_params), params_width(hw_params));

	pr_debug("[VADSP] %s()nid:%d -\n", __func__, vss->nid);
	return rc;
}

static int virtsnd_pcm_trigger_msg_send_sync(
	struct snd_pcm_substream *substream, int command)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_snd *snd = vss->snd;
	struct virtio_snd_msg *msg;
	unsigned long flags;
	int rc = 0;

	pr_debug("%s()nid:%d cmd:%d +\n", __func__, vss->nid, command);

	switch (command) {
	case SNDRV_PCM_TRIGGER_START:
	case SNDRV_PCM_TRIGGER_PAUSE_RELEASE:
		spin_lock_irqsave(&vss->lock, flags);
		vss->xfer_enabled = true;
		spin_unlock_irqrestore(&vss->lock, flags);
		msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_START,
						GFP_KERNEL);
		if (!msg) {
			spin_lock_irqsave(&vss->lock, flags);
			vss->xfer_enabled = false;
			spin_unlock_irqrestore(&vss->lock, flags);

			return -ENOMEM;
		}
		rc = virtsnd_ctl_msg_send_sync(snd, msg);
		break;
	case SNDRV_PCM_TRIGGER_SUSPEND:
		vss->suspended = true;
		fallthrough;
	case SNDRV_PCM_TRIGGER_STOP:
		// vss->stopped = true;
		fallthrough;
	case SNDRV_PCM_TRIGGER_PAUSE_PUSH:
		spin_lock_irqsave(&vss->lock, flags);
		vss->xfer_enabled = false;
		spin_unlock_irqrestore(&vss->lock, flags);

		msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_STOP,
						GFP_KERNEL);
		if (!msg)
			return -ENOMEM;

		rc = virtsnd_ctl_msg_send_sync(snd, msg);
		break;
	default:
		return -EINVAL;
	}
	pr_debug("%s()nid:%d cmd:%d rc:%d -\n", __func__, vss->nid, command, rc);
	return rc;
}

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
static unsigned int virtsnd_word_size_align(unsigned int in_size)
{
	unsigned int align_size;

	/* sram is device memory,need word size align,
	 * 8 byte for 64 bit platform
	 * [3:0] = 4'h0 for the convenience of the hardware implementation
	 */
	align_size = in_size & 0xFFFFFFF0;
	return align_size;
}

#endif

/**
 * virtsnd_pcm_pointer() - Get the current hardware position for the PCM
 *                         substream.
 * @substream: Kernel ALSA substream.
 *
 * Context: Any context. Takes and releases the VirtIO substream spinlock.
 * Return: Hardware position in frames inside [0 ... buffer_size) range.
 */
static snd_pcm_uframes_t
virtsnd_pcm_pointer(struct snd_pcm_substream *substream)
{
	unsigned long flags = 0;
#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	snd_pcm_uframes_t hw_ptr = SNDRV_PCM_POS_XRUN;

	spin_lock_irqsave(&vss->lock, flags);
	if (!vss->xfer_xrun)
		hw_ptr = bytes_to_frames(substream->runtime, vss->hw_ptr);
	spin_unlock_irqrestore(&vss->lock, flags);

	return hw_ptr;
#else
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_snd *snd = vss->snd;
	struct snd_pcm_runtime *vss_runtime = substream->runtime;
	unsigned int hw_ptr_lower32 = 0, hw_ptr_upper32 = 0;
	unsigned int hw_base_lower32 = 0, hw_base_upper32 = 0;
	unsigned long long hw_ptr = 0, hw_base = 0;
	snd_pcm_uframes_t hw_cur_ptr = SNDRV_PCM_POS_XRUN;
	bool is_error_case = false;

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	int task_id = get_taskid_by_nid(vss->nid);

	if (task_id > 0)
		return guest_get_pcm_pointer(substream);
#endif

	/* 64bit addr, upper32 or lower32 bit either might be 0 */
	if (memif_cur_addrs_msb[vss->nid] != NULL)
		hw_ptr_upper32 = readl(memif_cur_addrs_msb[vss->nid]);

	if (memif_cur_addrs[vss->nid] != NULL)
		hw_ptr_lower32 = readl(memif_cur_addrs[vss->nid]);

	if (hw_ptr_upper32 == 0 && hw_ptr_lower32 == 0) {
		dev_info(&snd->vdev->dev, "[%s][%d] hw_ptr_upper32 & lower32 both = 0 err\n", __func__, __LINE__);
		is_error_case = true;
		goto POINTER_RETURN_FRAMES;
	}

	if (memif_base_addrs_msb[vss->nid] != NULL)
		hw_base_upper32 = readl(memif_base_addrs_msb[vss->nid]);

	if (memif_base_addrs[vss->nid] != NULL)
		hw_base_lower32 = readl(memif_base_addrs[vss->nid]);

	if (hw_base_upper32 == 0 && hw_base_lower32 == 0) {
		dev_info(&snd->vdev->dev, "[%s][%d] hw_base_upper32 & lower32 both = 0 err\n", __func__, __LINE__);
		is_error_case = true;
		goto POINTER_RETURN_FRAMES;
	}

	hw_ptr = hw_ptr_upper32;
	hw_base = hw_base_upper32;
	hw_ptr = (hw_ptr << 32) | hw_ptr_lower32;
	hw_base = (hw_base << 32) | hw_base_lower32;

POINTER_RETURN_FRAMES:
	if (is_error_case)
		vss->hw_ptr = 0;
	else
		vss->hw_ptr = (size_t)(hw_ptr - hw_base);
	vss->hw_ptr = virtsnd_word_size_align(vss->hw_ptr);
	spin_lock_irqsave(&vss->lock, flags);
	if (!vss->xfer_xrun)
		hw_cur_ptr = bytes_to_frames(substream->runtime, vss->hw_ptr);
	spin_unlock_irqrestore(&vss->lock, flags);

	if (hw_cur_ptr > vss_runtime->buffer_size) {
		dev_info(&snd->vdev->dev, "[%s]warning offset:%lu hw_ptr:%llu hw_base:%llu, bufsize:%lu, cur:%lu\n",
				__func__, vss->hw_ptr, hw_ptr, hw_base, vss_runtime->buffer_size, hw_cur_ptr);
		hw_cur_ptr = SNDRV_PCM_POS_XRUN;
	}
	return hw_cur_ptr;
#endif
}

#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
static snd_pcm_uframes_t
virtsnd_timer_get_afe_pointer(struct snd_pcm_substream *substream)
{
	unsigned long flags = 0;
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct snd_pcm_runtime *vss_runtime = substream->runtime;
	struct virtio_snd *snd = vss->snd;
	unsigned int hw_ptr_lower32 = 0, hw_ptr_upper32 = 0;
	unsigned int hw_base_lower32 = 0, hw_base_upper32 = 0;
	unsigned long long hw_ptr = 0, hw_base = 0, hw_ptr_offset = 0;
	snd_pcm_uframes_t hw_cur_ptr = SNDRV_PCM_POS_XRUN;
	bool is_error_case = false;

	/* 64bit addr, upper32 or lower32 bit either might be 0 */
	if (memif_cur_addrs_msb[vss->nid] != NULL)
		hw_ptr_upper32 = readl(memif_cur_addrs_msb[vss->nid]);

	if (memif_cur_addrs[vss->nid] != NULL)
		hw_ptr_lower32 = readl(memif_cur_addrs[vss->nid]);

	if (hw_ptr_upper32 == 0 && hw_ptr_lower32 == 0) {
		dev_info(&snd->vdev->dev, "[%s][%d] hw_ptr_upper32 & lower32 both = 0 err\n", __func__, __LINE__);
		is_error_case = true;
		goto POINTER_RETURN_FRAMES;
	}

	if (memif_base_addrs_msb[vss->nid] != NULL)
		hw_base_upper32 = readl(memif_base_addrs_msb[vss->nid]);

	if (memif_base_addrs[vss->nid] != NULL)
		hw_base_lower32 = readl(memif_base_addrs[vss->nid]);

	if (hw_base_upper32 == 0 && hw_base_lower32 == 0) {
		dev_info(&snd->vdev->dev, "[%s][%d] hw_base_upper32 & lower32 both = 0 err\n", __func__, __LINE__);
		is_error_case = true;
		goto POINTER_RETURN_FRAMES;
	}

	hw_ptr = hw_ptr_upper32;
	hw_base = hw_base_upper32;
	hw_ptr = (hw_ptr << 32) | hw_ptr_lower32;
	hw_base = (hw_base << 32) | hw_base_lower32;

POINTER_RETURN_FRAMES:
	if (is_error_case)
		hw_ptr_offset = 0;
	else
		hw_ptr_offset = (size_t)(hw_ptr - hw_base);
	hw_ptr_offset = virtsnd_word_size_align(hw_ptr_offset);
	spin_lock_irqsave(&vss->lock, flags);
	if (!vss->xfer_xrun)
		hw_cur_ptr = bytes_to_frames(substream->runtime, hw_ptr_offset);
	spin_unlock_irqrestore(&vss->lock, flags);

	if (hw_cur_ptr > vss_runtime->buffer_size) {
		dev_info(&snd->vdev->dev, "[%s]warning offset:%llu hw_ptr:%llu hw_base:%llu, bufsize:%lu, cur:%lu\n",
				__func__, hw_ptr_offset, hw_ptr, hw_base, vss_runtime->buffer_size, hw_cur_ptr);
		hw_cur_ptr = SNDRV_PCM_POS_XRUN;
	}
	return hw_cur_ptr;
}

static enum hrtimer_restart virtsnd_timer_handler(struct hrtimer *virtio_timer)
{
	unsigned long flags = 0;
	snd_pcm_uframes_t curPointer = 0;
	snd_pcm_uframes_t interval = 0;
	struct virtio_pcm_substream *vss = NULL;
	struct snd_pcm_runtime *vss_runtime = NULL;
	uint64_t start_time = 0;
	uint64_t end_time = 0;

	vss = container_of(virtio_timer, struct virtio_pcm_substream, timer);
	if (!vss) {
		pr_info("[VADSP] %s() vss is NULL\n", __func__);
		return HRTIMER_NORESTART;
	}

	if (!vss->substream) {
		pr_info("[VADSP] %s() vss->substream is NULL\n", __func__);
		return HRTIMER_NORESTART;
	}

	vss_runtime = vss->substream->runtime;
	if (!vss_runtime) {
		pr_info("[VADSP] %s() vss_runtime is NULL\n", __func__);
		return HRTIMER_NORESTART;
	}

	start_time = get_time_ns();
restartTimer:
	spin_lock_irqsave(&vss->lock, flags);
	if (vss->stopped) {
		spin_unlock_irqrestore(&vss->lock, flags);
		return HRTIMER_NORESTART;
	}
	spin_unlock_irqrestore(&vss->lock, flags);
	curPointer = virtsnd_timer_get_afe_pointer(vss->substream);

	if (curPointer == SNDRV_PCM_POS_XRUN) {
		end_time = get_time_ns();
		virtsnd_mbrain_write_noise_data(1, vss->nid, VIRTSND_TIMER_IRQ_HANDLER,
				start_time, end_time, (u64)-1);
		return HRTIMER_NORESTART;
	}

	if (curPointer >= vss->prePointer)
		interval = curPointer - vss->prePointer;
	else
		interval = curPointer + vss_runtime->buffer_size - vss->prePointer;

	if (interval >= vss_runtime->period_size) {
		kthread_queue_work(&vss->timer_worker, &vss->timer_work);
		vss->prePointer += vss_runtime->period_size;
		vss->prePointer %= vss_runtime->buffer_size;
		goto restartTimer;
	} else {
		vss->delay_ns = (u64)(vss_runtime->period_size - interval) *
			NSEC_PER_SEC;
		do_div(vss->delay_ns, vss_runtime->rate);
		hrtimer_forward_now(virtio_timer, ns_to_ktime(vss->delay_ns));
	}
	end_time = get_time_ns();
	virtsnd_mbrain_write_noise_data(1, vss->nid, VIRTSND_TIMER_IRQ_HANDLER,
			start_time, end_time, vss->delay_ns);
	return HRTIMER_RESTART;
}
#endif

/**
 * virtsnd_pcm_hw_params() - Set the parameters of the PCM substream.
 * @substream: Kernel ALSA substream.
 * @hw_params: Hardware parameters.
 *
 * Context: Process context.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_pcm_hw_params(struct snd_pcm_substream *substream,
				 struct snd_pcm_hw_params *hw_params)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_device *vdev = vss->snd->vdev;
	int rc;
	int i;
	unsigned int params_buffer_size;
	uint64_t start_time = 0;
	uint64_t end_time = 0;
	uint64_t start_call_time = 0;
	uint64_t end_call_time = 0;
#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	int pcm_id;
	int use_dram_only = 0;
	struct snd_dma_buffer *dma_buf;
#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
	int ret = 0;
#endif
	start_time = get_time_ns();
	pcm_id = substream->pcm->device;
	dma_buf = &substream->dma_buffer;
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	pr_info("[VADSP] %s() pcm_id:%d, direction:%d task_id:%d, nid:%d\n", __func__,
		pcm_id, vss->direction, get_taskid_by_nid(pcm_id), vss->nid);
	pr_debug("[VADSP] %s() is_dsp_node:%d, is_adsp_memif:%d\n", __func__,
		is_dsp_node(pcm_id),  is_adsp_memif(vss->direction, pcm_id));

	if (pcm_id == KTV_LPBK_DL_MEMIF) {
		substream->wait_time = msecs_to_jiffies(params_period_size(hw_params)
				* 1600 / params_rate(hw_params));  // 1.6 * period size
		substream->wait_time = (substream->wait_time < 2) ? 2 : substream->wait_time;  // 2 jiffies at least
		pr_info("%s() low latency playback case wait_time:%ld\n", __func__, substream->wait_time);
	} else {
		substream->wait_time = msecs_to_jiffies(2 * 1000);  // others path set to 2s
		pr_info("%s() pcm id: %d, wait_time:%ld jiffies\n", __func__, pcm_id, substream->wait_time);
	}

	if (is_hostless_node(pcm_id) || is_dsp_node(pcm_id) || is_adsp_memif(vss->direction, pcm_id)) {
		if (is_adsp_fe_pcm(pcm_id)) {
			dma_buf->dev.type = SNDRV_DMA_TYPE_CONTINUOUS;
			dma_buf->dev.dev = substream->pcm->card->dev;
			dma_buf->private_data = NULL;
			dma_buf->dev.need_sync = true;
			rc = snd_pcm_lib_malloc_pages(substream,
							  params_buffer_bytes(hw_params));

			if (rc < 0) {
				dev_info(&vdev->dev, "%s() snd_pcm_lib_malloc_pages fail:%d\n",
				__func__, rc);
				return rc;
			}
#ifndef VADSP_FE_PCM_USE_DMA
			if (substream->runtime->dma_addr == 0)
				substream->runtime->dma_addr = virt_to_phys(substream->runtime->dma_area);
#endif
		} else
			snd_pcm_set_runtime_buffer(substream, NULL);

		start_call_time = get_time_ns();
		rc = virtsnd_pcm_hw_params_msg_send_sync(substream, hw_params);
		end_call_time = get_time_ns();
		end_time = end_call_time;
		virtsnd_mbrain_write_latency_data(vss->nid, VIRTSND_PCM_HW_PARAMS, start_time, end_time,
				start_call_time , end_call_time);

		pr_info("[VADSP] %s() LINE(%d) exit, pcm_id:%d, direction:%d task_id:%d, nid:%d\n", __func__,
				__LINE__, pcm_id, vss->direction, get_taskid_by_nid(pcm_id), vss->nid);
		return rc;
	}
#endif //CONFIG_MTK_VIRT_ADSP
#endif //CONFIG_SND_VIRTIO_MTK_PASSTHROUGH
#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
	//init timer
	vss->use_timer = true;
	vss->prePointer = 0;
	hrtimer_init(&vss->timer, CLOCK_MONOTONIC, HRTIMER_MODE_REL_PINNED);
	vss->timer.function = virtsnd_timer_handler;
	pr_debug("%s() init timer", __func__);
	kthread_init_worker(&vss->timer_worker);
	ret = snprintf(vss->timer_thread_name, sizeof(vss->timer_thread_name), "vafe_timer_%d", vss->nid);
	if (ret < 0 || ret >= sizeof(vss->timer_thread_name))
		pr_info("%s() fail to snprintf, ret = %d\n", __func__, ret);
	vss->timer_task = kthread_run(kthread_worker_fn,
		&vss->timer_worker, "%s", vss->timer_thread_name);
	if (IS_ERR(vss->timer_task)) {
		pr_info("%s() fail to create worker thread\n", __func__);
		return PTR_ERR(vss->timer_task);
	}
	kthread_init_work(&vss->timer_work, timer_work_function);
	struct sched_param param = { .sched_priority = 50 };

	ret = sched_setscheduler(vss->timer_task, SCHED_FIFO, &param);
	if ( ret != 0)
		pr_info("%s() fail to set RT scheduling ret = %d\n",__func__, ret);
	set_task_cpu_affinity(vss->timer_task);
#endif
	params_buffer_size = 0;
	pr_debug("%s() enter 1\n", __func__);

	start_call_time = get_time_ns();
	rc = virtsnd_pcm_hw_params_msg_send_sync(substream, hw_params);
	end_call_time = get_time_ns();

	if (rc)
		return rc;

	/*
	 * Free previously allocated messages if ops->hw_params() is called
	 * several times in a row, or if ops->hw_free() failed to free messages.
	 */
	virtsnd_pcm_msg_free(vss);

	for(i = 0; i < params_periods(hw_params); i ++)
		params_buffer_size +=  params_period_bytes(hw_params);

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	/*
	 * hw_params may be called several time,
	 * free sram of this substream first
	 */

	substream->runtime->dma_bytes = params_buffer_bytes(hw_params);
	// TODO remove this debug code.
	use_dram_only = 1;
	INIT_WORK(&vss->snd->sram_reg_control, virtsnd_sram_control_work);
	if (use_dram_only == 0 &&
	    mtk_audio_sram_allocate(vss->snd->sram,
				    &substream->runtime->dma_addr,
				    &substream->runtime->dma_area,
				    substream->runtime->dma_bytes,
				    substream,
				    params_format(hw_params), false, false) == 0) {
		rc = virtsnd_kctl_reg_shm(vss->snd, pcm_id,
				substream->runtime->dma_addr, substream->runtime->dma_bytes, 1);
		if (rc)
			return rc;

	} else {
		dma_buf->dev.type = SNDRV_DMA_TYPE_DEV;
		dma_buf->dev.dev = substream->pcm->card->dev;
		dma_buf->private_data = NULL;

		rc = snd_pcm_lib_malloc_pages(substream,
						   params_buffer_bytes(hw_params));
		if (rc < 0)
			return rc;

		memset_io(substream->runtime->dma_area, 0,
			substream->runtime->dma_bytes);
		pr_debug("%s() dma_addr: 0x%llx, bytes:%zu\n",
				__func__, substream->runtime->dma_addr, substream->runtime->dma_bytes);

		rc = virtsnd_kctl_reg_shm(vss->snd, pcm_id,
				substream->runtime->dma_addr, substream->runtime->dma_bytes, 0);
	}

#else
	rc = snd_pcm_lib_alloc_vmalloc_buffer(substream, params_buffer_size);

	if (rc < 0){
		dev_info(&vdev->dev, "SID %u: snd pcm allloc vmalloc failed %d\n",
			vss->sid, rc);
		return rc;
	}
#endif

	rc = virtsnd_pcm_msg_alloc(vss, params_periods(hw_params),
					 params_period_bytes(hw_params));
	end_time = get_time_ns();
	virtsnd_mbrain_write_latency_data(vss->nid, VIRTSND_PCM_HW_PARAMS, start_time, end_time,
			start_call_time , end_call_time);

	pr_info("%s() LINE(%d) exit\n", __func__, __LINE__);
	return rc;
}

/**
 * virtsnd_pcm_hw_free() - Reset the parameters of the PCM substream.
 * @substream: Kernel ALSA substream.
 *
 * Context: Process context.
 * Return: 0
 */

static int virtsnd_pcm_hw_free(struct snd_pcm_substream *substream)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_snd_msg *msg;
	int pcm_id = substream->pcm->device;
	int ret = 0;
#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	struct virtio_pcm *vpcm = snd_pcm_substream_chip(substream);
#if !IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
	if (is_memif_node(vss->nid))
		pAliveTimeInfoMem[vss->nid] = 0;
#endif
	pr_info("%s() pcm_id:%d, direction:%d nid:%d +\n", __func__, pcm_id, vss->direction, vss->nid);
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	if (is_hostless_node(pcm_id) || is_dsp_node(pcm_id) || is_adsp_memif(vss->direction, pcm_id)) {
		if (is_adsp_fe_pcm(pcm_id))
			snd_pcm_lib_free_pages(vss->substream);
		goto ctl_msg_send;
	}
#endif
#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
	if(vss->use_timer) {
		hrtimer_cancel(&vss->timer);
		vss->use_timer = false;
		kthread_flush_worker(&vss->timer_worker);
		pr_debug("%s() htimer cancel\n", __func__);
	}

	if (vss->timer_task) {
		kthread_stop(vss->timer_task);
		vss->timer_task = NULL;
		pr_debug("%s() kthread stop\n", __func__);
	}
#endif
	if (vpcm->data != NULL) {
		if (memif_cur_addrs[vss->nid] != NULL) {
			iounmap(memif_cur_addrs[vss->nid]);
			memif_cur_addrs[vss->nid] = NULL;
		}
		if (memif_cur_addrs_msb[vss->nid] != NULL) {
			iounmap(memif_cur_addrs_msb[vss->nid]);
			memif_cur_addrs_msb[vss->nid] = NULL;
		}
		if (memif_base_addrs[vss->nid] != NULL) {
			iounmap(memif_base_addrs[vss->nid]);
			memif_base_addrs[vss->nid] = NULL;
		}
		if (memif_base_addrs_msb[vss->nid] != NULL) {
			iounmap(memif_base_addrs_msb[vss->nid]);
			memif_base_addrs_msb[vss->nid] = NULL;
		}
	}

	virtsnd_kctl_unreg_shm(vss->snd, pcm_id, 1);
	virtsnd_kctl_unreg_shm(vss->snd, pcm_id, 0);
#ifdef USE_SRAM
	if (vss->snd->sram){
		mtk_audio_sram_free(vss->snd->sram, vss->substream);
	} else
#endif
	{
		snd_pcm_lib_free_pages(vss->substream);
	}

#endif
ctl_msg_send:
	/* If the queue is flushed, we can safely free the messages here. */
	if (!virtsnd_pcm_msg_pending_num(vss))
		virtsnd_pcm_msg_free(vss);

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)

	msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_FREE,
					GFP_KERNEL);
	if (!msg)
		return 0;

	ret = virtsnd_ctl_msg_send_sync(vss->snd, msg);
	pr_debug("%s() pcm_id:%d, direction:%d nid:%d ret:%d -\n", __func__, pcm_id, vss->direction, vss->nid, ret);
	return ret;
#endif
	return 0;
}

/**
 * virtsnd_pcm_prepare() - Prepare the PCM substream.
 * @substream: Kernel ALSA substream.
 *
 * Context: Process context.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_pcm_prepare(struct snd_pcm_substream *substream)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_device *vdev = vss->snd->vdev;
	struct virtio_snd_msg *msg;
	int ret = 0;
	uint64_t start_time = 0;
	uint64_t end_time = 0;
	uint64_t start_call_time = 0;
	uint64_t end_call_time = 0;

	pr_info("%s() nid:%d silence_size:%ld, buffer_size:%ld, silence_threshold:%ld boundary:%ld dir:%d+\n",
		__func__, vss->nid,
		substream->runtime->silence_size, substream->runtime->buffer_size,
		substream->runtime->silence_threshold, substream->runtime->boundary, vss->direction);
	pr_debug("%s() nid:%d stopthreshold:0x%lx ~0U:0x%x, ULONG_MAX:0x%lx\n", __func__,
			vss->nid, substream->runtime->stop_threshold,
			 ~(0U), ULONG_MAX);
	start_time = get_time_ns();
	/* The data type of stop_threshold in userspace is unsigned int.
	 * However its data type in kernel space is unsigned long.
	 * It needs to convert to ULONG_MAX in kernel space
	 */
	if (substream->runtime->stop_threshold == ~(0U))
		substream->runtime->stop_threshold = ULONG_MAX;
	/* The data type of silence_size in userspace is unsigned int.
	 * However its data type in kernel space is unsigned long.
	 * We need the special setting to convert to normal set silence flow
	 */
	if (substream->runtime->silence_size == substream->runtime->buffer_size &&
		substream->runtime->silence_threshold == substream->runtime->buffer_size) {
		pr_debug("%s() nid:%d silence_size:%ld boundary:%ld\n", __func__,
			vss->nid, substream->runtime->silence_size,
			 substream->runtime->boundary);
		substream->runtime->silence_size = substream->runtime->boundary;
		substream->runtime->silence_threshold = 0;
	}

	if (!vss->suspended) {
		if (virtsnd_pcm_msg_pending_num(vss)) {
			dev_info(&vdev->dev, "SID %u: invalid I/O queue state\n",
				vss->sid);
			return -EBADFD;
		}

		vss->buffer_bytes = snd_pcm_lib_buffer_bytes(substream);
		vss->hw_ptr = 0;
		vss->msg_last_enqueued = -1;
	} else {
		struct snd_pcm_runtime *runtime = substream->runtime;
		unsigned int buffer_bytes = snd_pcm_lib_buffer_bytes(substream);
		unsigned int period_bytes = snd_pcm_lib_period_bytes(substream);
		int rc;

		rc = virtsnd_pcm_dev_set_params(vss, buffer_bytes, period_bytes,
						runtime->channels,
						runtime->format, runtime->rate);
		if (rc) {
			dev_info(&vdev->dev, "SID %u: virtsnd_pcm_dev_set_params fail\n",
				vss->sid);
			return rc;
		}
	}

	vss->xfer_xrun = false;
	vss->suspended = false;
	vss->msg_count = 0;

	msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_PREPARE,
					GFP_KERNEL);
	if (!msg) {
		dev_info(&vdev->dev, "SID %u: virtsnd_pcm_ctl_msg_alloc fail\n",
			vss->sid);
		return -ENOMEM;
	}

	start_call_time = get_time_ns();
	ret = virtsnd_ctl_msg_send_sync(vss->snd, msg);
	end_call_time = get_time_ns();

	pr_debug("%s() nid:%d -\n", __func__, vss->nid);
	end_time = get_time_ns();
	virtsnd_mbrain_write_latency_data(vss->nid, VIRTSND_PCM_PREPARE,
			start_time, end_time, start_call_time , end_call_time);
	return ret;
}

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)

static int virtsnd_mtk_vpcm_set_enable(unsigned int start, const struct mtk_base_memif_data *data)
{
	if (data->enable_shift < 0) {
		// dev_info(afe->dev, "%s(), error, id %d, enable_shift < 0\n",
		//	 __func__, id);
		return 0;
	}
	return virtsnd_mtk_reg_update_bits(start + data->enable_reg,
				      1 << data->enable_shift,
				      1 << data->enable_shift);
}

static int virtsnd_mtk_vpcm_set_disable(unsigned int start, const struct mtk_base_memif_data *data)
{
	if (data->enable_shift < 0) {
		// dev_info(afe->dev, "%s(), error, id %d, enable_shift < 0\n",
		//	 __func__, id);
		return 0;
	}
	return virtsnd_mtk_reg_update_bits(start + data->enable_reg,
				      1 << data->enable_shift,
				      0);
}

int virtsnd_mtk_memif_set_addr(struct virtio_snd *snd, int pcm_id,
		       unsigned char *dma_area,
		       dma_addr_t dma_addr,
		       size_t dma_bytes)
{
	struct virtio_pcm *vpcm = virtsnd_pcm_find(snd, pcm_id);
	const struct mtk_base_memif_data *memif_data = vpcm->data;
	unsigned int start = snd->res.start;
	int msb_at_bit33 = upper_32_bits(dma_addr) ? 1 : 0;
	unsigned int phys_buf_addr = lower_32_bits(dma_addr);
	unsigned int phys_buf_addr_upper_32 = upper_32_bits(dma_addr);

	/* start */
	virtsnd_mtk_reg_write(start + memif_data->reg_ofs_base,
			 phys_buf_addr);
	/* end */
	if (memif_data->reg_ofs_end)
		virtsnd_mtk_reg_write(start + memif_data->reg_ofs_end,
				 phys_buf_addr + dma_bytes - 1);
	else
		virtsnd_mtk_reg_write(start + memif_data->reg_ofs_base +
				 8,
				 phys_buf_addr + dma_bytes - 1);

	/* set start, end, upper 32 bits */
	if (memif_data->reg_ofs_base_msb) {
		virtsnd_mtk_reg_write(start + memif_data->reg_ofs_base_msb,
				 phys_buf_addr_upper_32);
		virtsnd_mtk_reg_write(start + memif_data->reg_ofs_end_msb,
				 phys_buf_addr_upper_32);
	}

	/* set MSB to 33-bit */
	if (memif_data->msb_reg >= 0)
		virtsnd_mtk_reg_update_bits(start + memif_data->msb_reg,
				1 << memif_data->msb_shift,
				msb_at_bit33 << memif_data->msb_shift);

	return 0;
}

#endif

/**
 * virtsnd_pcm_trigger() - Process command for the PCM substream.
 * @substream: Kernel ALSA substream.
 * @command: Substream command (SNDRV_PCM_TRIGGER_XXX).
 *
 * Context: Any context. Takes and releases the VirtIO substream spinlock.
 *          May take and release the tx/rx queue spinlock.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_pcm_trigger(struct snd_pcm_substream *substream, int command)
{
#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_snd *snd = vss->snd;
	struct virtio_snd_queue *queue;
	struct virtio_snd_msg *msg;
	unsigned long flags;
	int rc = 0;

	switch (command) {
	case SNDRV_PCM_TRIGGER_START:
	case SNDRV_PCM_TRIGGER_PAUSE_RELEASE:
		queue = virtsnd_pcm_queue(vss);

		spin_lock_irqsave(&queue->lock, flags);
		spin_lock(&vss->lock);
		rc = virtsnd_pcm_msg_send(vss);
		if (!rc)
			vss->xfer_enabled = true;
		spin_unlock(&vss->lock);
		spin_unlock_irqrestore(&queue->lock, flags);
		if (rc)
			return rc;

		msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_START,
						GFP_KERNEL);
		if (!msg) {
			spin_lock_irqsave(&vss->lock, flags);
			vss->xfer_enabled = false;
			spin_unlock_irqrestore(&vss->lock, flags);

			return -ENOMEM;
		}

		return virtsnd_ctl_msg_send_sync(snd, msg);
	case SNDRV_PCM_TRIGGER_SUSPEND:
		vss->suspended = true;
	case SNDRV_PCM_TRIGGER_STOP:
		vss->stopped = true;
	case SNDRV_PCM_TRIGGER_PAUSE_PUSH:
		spin_lock_irqsave(&vss->lock, flags);
		vss->xfer_enabled = false;
		spin_unlock_irqrestore(&vss->lock, flags);

		msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_STOP,
						GFP_KERNEL);
		if (!msg)
			return -ENOMEM;

		return virtsnd_ctl_msg_send_sync(snd, msg);
	default:
		return -EINVAL;
	}
#else

	struct snd_pcm_runtime * const runtime = substream->runtime;
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_snd *snd = vss->snd;
	int id = vss->nid;
	struct virtio_pcm *vpcm = virtsnd_pcm_find(snd, vss->nid);
	const struct mtk_base_memif_data *memif_data = vpcm->data;
	struct mtk_base_afe_irq *irqs = &snd->irqs[vpcm->irq_usage];
	const struct mtk_base_irq_data *irq_data = irqs->irq_data;
	unsigned int counter = runtime->period_size;
	unsigned int start = snd->res.start;
#if !IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
	unsigned int rate = runtime->rate;
	int fs;
#endif
	int ret;
	uint64_t start_time = 0;
	uint64_t end_time = 0;
	uint64_t start_call_time = 0;
	uint64_t end_call_time = 0;
	int task_id = 0;

	start_time = get_time_ns();
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	int pcm_id = substream->pcm->device;

	pr_debug("[VADSP] %s() pcm_id:%d, direction:%d task_id:%d, nid:%d\n",
			__func__, pcm_id, vss->direction, get_taskid_by_nid(pcm_id), vss->nid);

	if (command == SNDRV_PCM_TRIGGER_STOP) {
		task_id = get_taskid_by_nid(vss->nid);

		if (task_id > 0)
			virtio_adsp_reset_pointer(task_id);
	}

	if (pcm_id != KTV_LPBK_DL_MEMIF) {
		start_call_time = get_time_ns();
		ret = virtsnd_pcm_trigger_msg_send_sync(substream, command);
#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
		if (vss->use_timer){
			switch (command) {
			case SNDRV_PCM_TRIGGER_START:
				vss->delay_ns = counter * NSEC_PER_SEC;
				do_div(vss->delay_ns, runtime->rate);
				hrtimer_start(&vss->timer, ns_to_ktime(vss->delay_ns), HRTIMER_MODE_REL_PINNED);
				pr_info("%s(), period_size = %u, rate = %u delay_ns = %llu id=%d htrtime start\n",
					__func__, counter, runtime->rate, vss->delay_ns, vss->nid);
			break;
			}
		}
#endif
		end_call_time = get_time_ns();
		end_time = end_call_time;
		virtsnd_mbrain_write_latency_data(vss->nid, VIRTSND_PCM_TRIGGER,
				start_time, end_time, start_call_time , end_call_time);
		return ret;
	}
	dev_info(&snd->vdev->dev, "%s(), pcm_id %d trigger start by virtio-snd directly\n", __func__, pcm_id);
#endif
	memif_data = vpcm->data;
	if (memif_data == NULL) {
		dev_info(&snd->vdev->dev, "%s(), memif_data NULL\n", __func__);
		return -1;
	}
	if (vpcm->irq_usage < 0) {
		dev_info(&snd->vdev->dev, "%s(), irq_usage:%d\n", __func__, vpcm->irq_usage);
		return -1;
	}
	irqs = &snd->irqs[vpcm->irq_usage];
	if (irqs == NULL) {
		dev_info(&snd->vdev->dev, "%s(), irqs NULL\n", __func__);
		return -1;
	}
	irq_data = irqs->irq_data;
	if (irq_data == NULL) {
		dev_info(&snd->vdev->dev, "%s(), irq_data NULL\n", __func__);
		return -1;
	}
	dev_info(&snd->vdev->dev, "%s(), vss->nid = %d, command = %d\n",
				__func__, vss->nid, command);

	switch (command) {
	case SNDRV_PCM_TRIGGER_START:
	case SNDRV_PCM_TRIGGER_RESUME:

		// spin_lock_irqsave(&vss->lock, flags);
		ret = virtsnd_mtk_vpcm_set_enable(start, memif_data);
		if (ret) {
			dev_info(&snd->vdev->dev, "%s(), error, id %d, memif enable, ret %d\n",
				__func__, id, ret);
			return ret;
		}
#if !IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
		/* set irq counter */
		virtsnd_mtk_reg_update_bits(start + irq_data->irq_cnt_reg,
				       irq_data->irq_cnt_maskbit
				       << irq_data->irq_cnt_shift,
				       counter << irq_data->irq_cnt_shift);

		/* set irq fs */
		fs = snd->irq_fs(substream, rate);

		if (fs < 0)
			return -EINVAL;

		vss->xfer_enabled = true;

		if (irq_data->irq_fs_reg >= 0) {
			virtsnd_mtk_reg_update_bits(start + irq_data->irq_fs_reg,
					irq_data->irq_fs_maskbit
					<< irq_data->irq_fs_shift,
					fs << irq_data->irq_fs_shift);
		}

		/* enable interrupt */
		virtsnd_mtk_reg_update_bits(start + irq_data->irq_en_reg,
					   1 << irq_data->irq_en_shift,
					   1 << irq_data->irq_en_shift);

		virtsnd_mtk_reg_update_bits(start + AFE_TDM_CON1,
				   TDM_EN_MASK_SFT, 0x1 << TDM_EN_SFT);
		dev_info(&snd->vdev->dev, "%s(), tdm con1 0x%8x = 0x%08x\n",
				__func__, start + AFE_TDM_CON1, 0x1 << TDM_EN_SFT);
#endif
#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
		if (vss->use_timer){
			switch (command) {
			case SNDRV_PCM_TRIGGER_START:
				vss->delay_ns = counter * NSEC_PER_SEC;
				do_div(vss->delay_ns, runtime->rate);
				hrtimer_start(&vss->timer, ns_to_ktime(vss->delay_ns), HRTIMER_MODE_REL_PINNED);
				pr_info("%s(), period_size = %u, rate = %u delay_ns = %llu htrtime start\n",
					__func__, counter, runtime->rate, vss->delay_ns);
			break;
			}
		}
#endif
		end_time = get_time_ns();
		virtsnd_mbrain_write_latency_data(vss->nid, VIRTSND_PCM_TRIGGER, start_time, end_time, 0 , 0);
		return 0;

	case SNDRV_PCM_TRIGGER_STOP:
	case SNDRV_PCM_TRIGGER_SUSPEND:
		// spin_lock_irqsave(&vss->lock, flags);
		ret = virtsnd_mtk_vpcm_set_disable(start, memif_data);

		vss->xfer_enabled = false;

		if (ret) {
			dev_info(&snd->vdev->dev, "%s(), error, id %d, memif enable, ret %d\n",
				__func__, id, ret);
		}
#if !IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
		/* disable interrupt */
		virtsnd_mtk_reg_update_bits(start + irq_data->irq_en_reg,
					   1 << irq_data->irq_en_shift,
					   0 << irq_data->irq_en_shift);

		/* and clear pending IRQ */
		virtsnd_mtk_reg_write(start + irq_data->irq_clr_reg,
				 1 << irq_data->irq_clr_shift);
		// spin_unlock_irqrestore(&vss->lock, flags);
		/* disable tdm */
		virtsnd_mtk_reg_update_bits(start + AFE_TDM_CON1,
				   TDM_EN_MASK_SFT, 0);
#endif
		return ret;
	default:
		return -EINVAL;
	}

#endif
}

/**
 * virtsnd_pcm_sync_stop() - Synchronous PCM substream stop.
 * @substream: Kernel ALSA substream.
 *
 * The function can be called both from the upper level or from the driver
 * itself.
 *
 * Context: Process context. Takes and releases the VirtIO substream spinlock.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_pcm_sync_stop(struct snd_pcm_substream *substream)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct virtio_snd *snd = vss->snd;
	struct virtio_snd_msg *msg;
	unsigned int js = msecs_to_jiffies(virtsnd_msg_timeout_ms);
	int rc;
#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	cancel_work_sync(&vss->elapsed_period);
#endif
	if (!vss->stopped)
		return 0;

	msg = virtsnd_pcm_ctl_msg_alloc(vss, VIRTIO_SND_R_PCM_RELEASE,
					GFP_KERNEL);
	if (!msg)
		return -ENOMEM;

	rc = virtsnd_ctl_msg_send_sync(snd, msg);
	if (rc)
		return rc;

	/*
	 * The spec states that upon receipt of the RELEASE command "the device
	 * MUST complete all pending I/O messages for the specified stream ID".
	 * Thus, we consider the absence of I/O messages in the queue as an
	 * indication that the substream has been released.
	 */
	rc = wait_event_interruptible_timeout(vss->msg_empty,
					      !virtsnd_pcm_msg_pending_num(vss),
					      js);
	if (rc <= 0) {
		dev_info(&snd->vdev->dev, "SID %u: failed to flush I/O queue\n",
			 vss->sid);

		return !rc ? -ETIMEDOUT : rc;
	}

	vss->stopped = false;

	return 0;
}

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)

static void *virtsnd_get_dma_ptr(struct snd_pcm_runtime *runtime,
			   int channel, unsigned long pos)
{
	return runtime->dma_area + pos +
		channel * (runtime->dma_bytes / runtime->channels);
}

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
static void *virtsnd_get_dma_phy_addr(struct snd_pcm_runtime *runtime,
			   int channel, unsigned long pos)
{
	return (void *)(runtime->dma_addr + pos +
		channel * (runtime->dma_bytes / runtime->channels));
}
#endif

uint64_t afe_copy_cnt[MT6995_MEMIF_NUM] = {0};
static int virtsnd_pcm_copy(struct snd_pcm_substream *substream, int channel,
			 unsigned long pos,  struct iov_iter *iter,
			 unsigned long bytes)
{
	struct virtio_pcm_substream *vss = snd_pcm_substream_chip(substream);
	struct snd_pcm_runtime *runtime = substream->runtime;
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	int pcm_id = substream->pcm->device;
	uint64_t start_time = 0;
	uint64_t end_time = 0;

	if (runtime->dma_area == NULL) {
		pr_info("%s() runtime->dma_area == NULL\n", __func__);
		return -EFAULT;
	}

	if (vss->direction == VIRTIO_SND_D_OUTPUT) {
		if (is_dsp_node(pcm_id)) {
			int32_t task_id = get_taskid_by_nid(pcm_id);

			if (task_id < 0) {
				pr_info("%s() task id %d is invalid\n", __func__, task_id);
				return -EFAULT;
			}
			uint64_t phy_addr = (uint64_t)virtsnd_get_dma_phy_addr(runtime, channel, pos);

			if (copy_from_iter(virtsnd_get_dma_ptr(runtime, channel, pos), bytes, iter) != bytes)
				return -EFAULT;
			guest_copy_pcm_dl(task_id, phy_addr, bytes);
		} else {
			start_time = get_time_ns();
			if (copy_from_iter(virtsnd_get_dma_ptr(runtime, channel, pos), bytes, iter) != bytes)
				return -EFAULT;
			end_time = get_time_ns();
			if (is_memif_node(vss->nid)) {
				afe_copy_cnt[vss->nid]++;
				virtsnd_mbrain_write_noise_data(1, vss->nid, VIRTSND_PCM_COPY_USER,
						start_time, end_time, afe_copy_cnt[vss->nid]);
#if !IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
				/* When afe_copy_cnt is an integer multiple of
				 * androidAliveTimeoutMs  / (UPDATE_ALIVE_TIME_MULTIPLIER *PeriodMs),
				 * update the latest Android system time (ms)
				 * to share mem for yocto checking
				 */
				unsigned long update_copy_count = 0;

				if (runtime->period_size != 0 &&  runtime->rate != 0) {
					update_copy_count = (androidAliveTimeoutMs / UPDATE_ALIVE_TIME_MULTIPLIER) /
						(1000 * runtime->period_size / runtime->rate);
				}
				if (update_copy_count != 0 ) {
					if (afe_copy_cnt[vss->nid] % update_copy_count == 0) {
						pAliveTimeInfoMem[vss->nid] = get_time_ns() / 1000000;
						pr_debug("%s() vss->nid:%d, pAliveTimeInfoMem = %llu afe_copy_cnt = %llu\n",
							__func__, vss->nid, pAliveTimeInfoMem[vss->nid],
							afe_copy_cnt[vss->nid]);
					}
				}
#endif
			}
		}
	} else {
		if (is_dsp_node(pcm_id)) {
			int32_t task_id = get_taskid_by_nid(pcm_id);
			uint64_t phy_addr = (uint64_t)virtsnd_get_dma_phy_addr(runtime, channel, pos);

			guest_copy_pcm_ul(task_id, phy_addr, bytes);
			if (copy_to_iter(virtsnd_get_dma_ptr(runtime, channel, pos),
					bytes, iter) != bytes)
				return -EFAULT;
		} else {
			start_time = get_time_ns();
			if (copy_to_iter(virtsnd_get_dma_ptr(runtime, channel, pos),
					bytes, iter) != bytes)
				return -EFAULT;
			end_time = get_time_ns();
			if (is_memif_node(vss->nid)) {
				afe_copy_cnt[vss->nid]++;
				virtsnd_mbrain_write_noise_data(1, vss->nid, VIRTSND_PCM_COPY_USER,
						start_time, end_time, afe_copy_cnt[vss->nid]);
			}
		}
	}
	return 0;
#endif

	if (vss->direction == VIRTIO_SND_D_OUTPUT){
		if (copy_from_iter(virtsnd_get_dma_ptr(runtime, channel, pos), bytes, iter) != bytes)
			return -EFAULT;
	} else {
		if (copy_to_iter(virtsnd_get_dma_ptr(runtime, channel, pos),
				bytes, iter) != bytes)
			return -EFAULT;
	}

	return 0;
}
#endif

#ifdef SET_SILENCE_DEBUG
static int virtsnd_fill_silence(struct snd_pcm_substream *substream, int channel,
				unsigned long pos, unsigned long bytes)
{
	struct snd_pcm_runtime *runtime = substream->runtime;

	pr_info("%s() appl:%lu old hw:%lu silence_start:%lu pos:%lu bytes:%lu\n", __func__,
			runtime->control->appl_ptr, runtime->status->hw_ptr,
			runtime->silence_start, pos, bytes);

	return snd_pcm_format_set_silence(runtime->format,
			runtime->dma_area + pos + channel * (runtime->dma_bytes / runtime->channels),
			bytes * 8 / runtime->sample_bits);
}
#endif

/* PCM substream operators map. */
const struct snd_pcm_ops virtsnd_pcm_ops = {
	.open = virtsnd_pcm_open,
	.close = virtsnd_pcm_close,
	.ioctl = snd_pcm_lib_ioctl,
	.hw_params = virtsnd_pcm_hw_params,
	.hw_free = virtsnd_pcm_hw_free,
	.prepare = virtsnd_pcm_prepare,
	.trigger = virtsnd_pcm_trigger,
	.sync_stop = virtsnd_pcm_sync_stop,
	.pointer = virtsnd_pcm_pointer,
#ifdef SET_SILENCE_DEBUG
	.fill_silence = virtsnd_fill_silence,
#endif
#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	.copy = virtsnd_pcm_copy,
#endif
};
