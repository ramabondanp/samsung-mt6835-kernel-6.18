/* SPDX-License-Identifier: GPL-2.0+ */
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virtio-snd: Virtio sound device
 * Copyright (C) 2021 OpenSynergy GmbH
 */
#ifndef VIRTIO_SND_PCM_H
#define VIRTIO_SND_PCM_H

#include <uapi/linux/virtio_snd.h>
#include <linux/atomic.h>
#include <linux/virtio_config.h>
#include <sound/pcm.h>
#include <linux/hrtimer.h>
#include <linux/kthread.h>

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
#include "mtk-base-afe.h"
#include "mt6995-reg.h"
#include "mt6995-afe-common.h"
#endif

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
#include "virtio-adsp.h"
#endif

struct virtio_pcm;
struct virtio_pcm_msg;

/**
 * struct virtio_pcm_substream - VirtIO PCM substream.
 * @snd: VirtIO sound device.
 * @nid: Function group node identifier.
 * @sid: Stream identifier.
 * @direction: Stream data flow direction (SNDRV_PCM_STREAM_XXX).
 * @features: Stream VirtIO feature bit map (1 << VIRTIO_SND_PCM_F_XXX).
 * @substream: Kernel ALSA substream.
 * @hw: Kernel ALSA substream hardware descriptor.
 * @elapsed_period: Kernel work to handle the elapsed period state.
 * @lock: Spinlock that protects fields shared by interrupt handlers and
 *        substream operators.
 * @buffer_bytes: Current buffer size in bytes.
 * @hw_ptr: Substream hardware pointer value in bytes [0 ... buffer_bytes).
 * @xfer_enabled: Data transfer state (0 - off, 1 - on).
 * @xfer_xrun: Data underflow/overflow state (0 - no xrun, 1 - xrun).
 * @stopped: True if the substream is stopped and must be released on the device
 *           side.
 * @suspended: True if the substream is suspended and must be reconfigured on
 *             the device side at resume.
 * @msgs: Allocated I/O messages.
 * @nmsgs: Number of allocated I/O messages.
 * @msg_last_enqueued: Index of the last I/O message added to the virtqueue.
 * @msg_count: Number of pending I/O messages in the virtqueue.
 * @msg_empty: Notify when msg_count is zero.
 */

 #define MAX_NAME_LEN 256

struct virtio_pcm_substream {
	struct virtio_snd *snd;
	u32 nid;
	u32 sid;
	u32 direction;
	u32 features;
	struct snd_pcm_substream *substream;
	struct snd_pcm_hardware hw;
	struct work_struct elapsed_period;
	spinlock_t lock;
	size_t buffer_bytes;
	size_t hw_ptr;
	bool xfer_enabled;
	bool xfer_xrun;
	bool stopped;
	bool suspended;
	struct virtio_pcm_msg **msgs;
	unsigned int nmsgs;
	int msg_last_enqueued;
	unsigned int msg_count;
	wait_queue_head_t msg_empty;
#if IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_USE_TIMER)
	u64 delay_ns;
	bool use_timer;
	struct hrtimer timer;
	snd_pcm_uframes_t prePointer;
	struct kthread_worker timer_worker;
	struct task_struct *timer_task;
	struct kthread_work timer_work;
	char timer_thread_name[MAX_NAME_LEN];
#endif
};

/**
 * struct virtio_pcm_stream - VirtIO PCM stream.
 * @substreams: VirtIO substreams belonging to the stream.
 * @nsubstreams: Number of substreams.
 * @chmaps: Kernel channel maps belonging to the stream.
 * @nchmaps: Number of channel maps.
 */
struct virtio_pcm_stream {
	struct virtio_pcm_substream **substreams;
	u32 nsubstreams;
	struct snd_pcm_chmap_elem *chmaps;
	u32 nchmaps;
};

/**
 * struct virtio_pcm - VirtIO PCM device.
 * @list: VirtIO PCM list entry.
 * @nid: Function group node identifier.
 * @pcm: Kernel PCM device.
 * @streams: VirtIO PCM streams (playback and capture).
 */
struct virtio_pcm {
	struct list_head list;
	u32 nid;
#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	const struct mtk_base_memif_data *data;
	int irq_usage;
	int const_irq;
#endif
	struct snd_pcm *pcm;
	struct virtio_pcm_stream streams[SNDRV_PCM_STREAM_LAST + 1];
};

#if defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
struct virtsnd_nid_to_memifid_mapping {
	/* DAI description */
	const char *name;
	unsigned int id;
};
static struct virtsnd_nid_to_memifid_mapping nid_to_mt6995_memifid[]={
	{
		.name = "DL0",
		.id = MT6995_MEMIF_DL0,
	},
	{
		.name = "DL1",
		.id = MT6995_MEMIF_DL1,
	},
	{
		.name = "DL2",
		.id = MT6995_MEMIF_DL2,
	},
	{
		.name = "DL3",
		.id = MT6995_MEMIF_DL3,
	},
	{
		.name = "DL4",
		.id = MT6995_MEMIF_DL4,
	},
	{
		.name = "DL5",
		.id = MT6995_MEMIF_DL5,
	},
	{
		.name = "DL6",
		.id = MT6995_MEMIF_DL6,
	},
	{
		.name = "DL7",
		.id = MT6995_MEMIF_DL7,
	},
	{
		.name = "DL8",
		.id = MT6995_MEMIF_DL8,
	},
	{
		.name = "DL44",
		.id = MT6995_MEMIF_DL44,
	},
	{
		.name = "DL45",
		.id = MT6995_MEMIF_DL45,
	},
	{
		.name = "DL46",
		.id = MT6995_MEMIF_DL46,
	},
	{
		.name = "DL_24CH",
		.id = MT6995_MEMIF_DL_24CH,
	},
	{
		.name = "UL0",
		.id = MT6995_MEMIF_VUL0,
	},
	{
		.name = "UL1",
		.id = MT6995_MEMIF_VUL1,
	},
	{
		.name = "UL2",
		.id = MT6995_MEMIF_VUL2,
	},
	{
		.name = "UL3",
		.id = MT6995_MEMIF_VUL3,
	},
	{
		.name = "UL4",
		.id = MT6995_MEMIF_VUL4,
	},
	{
		.name = "UL5",
		.id = MT6995_MEMIF_VUL5,
	},
	{
		.name = "UL6",
		.id = MT6995_MEMIF_VUL6,
	},
	{
		.name = "UL7",
		.id = MT6995_MEMIF_VUL7,
	},
	{
		.name = "UL8",
		.id = MT6995_MEMIF_VUL8,
	},
	{
		.name = "UL9",
		.id = MT6995_MEMIF_VUL9,
	},
	{
		.name = "UL10",
		.id = MT6995_MEMIF_VUL9,
	},
	{
		.name = "UL37",
		.id = MT6995_MEMIF_VUL37,
	},
	{
		.name = "UL38",
		.id = MT6995_MEMIF_VUL38,
	},
	{
		.name = "UL_CM0",
		.id = MT6995_MEMIF_VUL_CM0,
	},
	{
		.name = "UL_CM1",
		.id = MT6995_MEMIF_VUL_CM1,
	},
	{
		.name = "UL_CM2",
		.id = MT6995_MEMIF_VUL_CM2,
	},
};
#endif
extern const struct snd_pcm_ops virtsnd_pcm_ops;

/// register operation
int virtsnd_write_reg(int reg, unsigned int res);
int virtsnd_read_reg(int reg, unsigned int *res);
int virtsnd_mtk_reg_update_bits(int reg,
			   unsigned int mask,
			   unsigned int val);
int virtsnd_mtk_reg_write(int reg, unsigned int val);
//

int virtsnd_pcm_validate(struct virtio_device *vdev);

int virtsnd_pcm_parse_cfg(struct virtio_snd *snd);

int virtsnd_pcm_build_devs(struct virtio_snd *snd);

void virtsnd_pcm_event(struct virtio_snd *snd, struct virtio_snd_event *event);

void virtsnd_pcm_tx_notify_cb(struct virtqueue *vqueue);

void virtsnd_pcm_rx_notify_cb(struct virtqueue *vqueue);

struct virtio_pcm *virtsnd_pcm_find(struct virtio_snd *snd, u32 nid);

struct virtio_pcm *virtsnd_pcm_find_or_create(struct virtio_snd *snd, u32 nid);

struct virtio_snd_msg *
virtsnd_pcm_ctl_msg_alloc(struct virtio_pcm_substream *vss,
			  unsigned int command, gfp_t gfp);

int virtsnd_pcm_msg_alloc(struct virtio_pcm_substream *vss,
			  unsigned int periods, unsigned int period_bytes);

void virtsnd_pcm_msg_free(struct virtio_pcm_substream *vss);

int virtsnd_pcm_msg_send(struct virtio_pcm_substream *vss);

unsigned int virtsnd_pcm_msg_pending_num(struct virtio_pcm_substream *vss);

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
snd_pcm_uframes_t guest_get_pcm_pointer(struct snd_pcm_substream *substream);
int32_t guest_copy_pcm_dl(uint64_t task_id, uint64_t phy_addr, uint64_t copy_size);
int32_t guest_copy_pcm_ul(uint64_t task_id, uint64_t phy_addr, uint64_t copy_size);
int32_t guest_pcm_trigger(uint64_t type, uint64_t task_id, uint64_t trigger);
#endif
bool is_memif_node(u32 pcm_id);
bool is_hostless_node(u32 pcm_id);
bool is_dsp_node(u32 pcm_id);
bool is_btsvsd_node(u32 pcm_id);
int is_adsp_memif(int direction, int pcm_id);
#endif /* VIRTIO_SND_PCM_H */
