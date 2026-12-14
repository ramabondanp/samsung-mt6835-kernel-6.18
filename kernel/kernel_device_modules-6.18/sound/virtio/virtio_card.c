// SPDX-License-Identifier: GPL-2.0+
/*
 * Copyright (c) 2024 MediaTek Inc.
 * virtio-snd: Virtio sound device
 * Copyright (C) 2021 OpenSynergy GmbH
 */
#include <linux/module.h>
#include <linux/moduleparam.h>
#include <linux/virtio_config.h>
#include <linux/dma-map-ops.h>
#include <linux/dma-mapping.h>
#include <sound/initval.h>
#include <sound/control.h>
#include <uapi/linux/virtio_ids.h>
//#include <uapi/linux/virtio_thread.h>
#include "virt_utils.h"
#include "virtio_card.h"
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
#include "virt_adsp.h"
#include "virt_ipi.h"
#endif

u32 virtsnd_msg_timeout_ms = MSEC_PER_SEC;
module_param_named(msg_timeout_ms, virtsnd_msg_timeout_ms, uint, 0644);
MODULE_PARM_DESC(msg_timeout_ms, "Message completion timeout in milliseconds");

/* MT8678 DMA accesses DRAM bit is 41 (LSB 32 + MSB 9); other ICs may be different. */
#define DMA_ACCESS_DRAM_BIT 41

#if !IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
void *time_virt_addr;
dma_addr_t dma_handle;
uint64_t *pAliveTimeInfoMem;
#endif

static void virtsnd_remove(struct virtio_device *vdev);

/**
 * virtsnd_event_send() - Add an event to the event queue.
 * @vqueue: Underlying event virtqueue.
 * @event: Event.
 * @notify: Indicates whether or not to send a notification to the device.
 * @gfp: Kernel flags for memory allocation.
 *
 * Context: Any context.
 */
static void virtsnd_event_send(struct virtqueue *vqueue,
			       struct virtio_snd_event *event, bool notify,
			       gfp_t gfp)
{
	struct scatterlist sg;
	struct scatterlist *psgs[1] = { &sg };

	/* reset event content */
	memset(event, 0, sizeof(*event));

	sg_init_one(&sg, event, sizeof(*event));

	if (virtqueue_add_sgs(vqueue, psgs, 0, 1, event, gfp) || !notify)
		return;

	if (virtqueue_kick_prepare(vqueue))
		virtqueue_notify(vqueue);
}

/**
 * virtsnd_event_dispatch() - Dispatch an event from the device side.
 * @snd: VirtIO sound device.
 * @event: VirtIO sound event.
 *
 * Context: Any context.
 */
static void virtsnd_event_dispatch(struct virtio_snd *snd,
				   struct virtio_snd_event *event)
{
	switch (le32_to_cpu(event->hdr.code)) {
	case VIRTIO_SND_EVT_JACK_CONNECTED:
	case VIRTIO_SND_EVT_JACK_DISCONNECTED:
		virtsnd_jack_event(snd, event);
		break;
	case VIRTIO_SND_EVT_PCM_PERIOD_ELAPSED:
	case VIRTIO_SND_EVT_PCM_XRUN:
		virtsnd_pcm_event(snd, event);
		break;
	case VIRTIO_SND_EVT_CTL_NOTIFY:
		virtsnd_kctl_event(snd, event);
		break;
	}
}

/**
 * virtsnd_event_notify_cb() - Dispatch all reported events from the event queue.
 * @vqueue: Underlying event virtqueue.
 *
 * This callback function is called upon a vring interrupt request from the
 * device.
 *
 * Context: Interrupt context.
 */
static void virtsnd_event_notify_cb(struct virtqueue *vqueue)
{
	struct virtio_snd *snd = vqueue->vdev->priv;
	struct virtio_snd_queue *queue = virtsnd_event_queue(snd);
	struct virtio_snd_event *event;
	u32 length;
	unsigned long flags;

	spin_lock_irqsave(&queue->lock, flags);
	do {
		virtqueue_disable_cb(vqueue);
		while ((event = virtqueue_get_buf(vqueue, &length))) {
			virtsnd_event_dispatch(snd, event);
			virtsnd_event_send(vqueue, event, true, GFP_ATOMIC);
		}
		if (unlikely(virtqueue_is_broken(vqueue)))
			break;
	} while (!virtqueue_enable_cb(vqueue));
	spin_unlock_irqrestore(&queue->lock, flags);
}

/**
 * virtsnd_find_vqs() - Enumerate and initialize all virtqueues.
 * @snd: VirtIO sound device.
 *
 * After calling this function, the event queue is disabled.
 *
 * Context: Any context.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_find_vqs(struct virtio_snd *snd)
{
	struct virtio_device *vdev = snd->vdev;
	struct virtqueue_info vqs_info[VIRTIO_SND_VQ_MAX] = {
		[VIRTIO_SND_VQ_CONTROL] = { "virtsnd-ctl",
					    virtsnd_ctl_notify_cb },
		[VIRTIO_SND_VQ_EVENT] = { "virtsnd-event",
					  virtsnd_event_notify_cb },
		[VIRTIO_SND_VQ_TX] = { "virtsnd-tx",
				       virtsnd_pcm_tx_notify_cb },
		[VIRTIO_SND_VQ_RX] = { "virtsnd-rx",
				       virtsnd_pcm_rx_notify_cb },
	};
	struct virtqueue *vqs[VIRTIO_SND_VQ_MAX] = { 0 };
	unsigned int i;
	unsigned int n;
	int rc;

	rc = virtio_find_vqs(vdev, VIRTIO_SND_VQ_MAX, vqs, vqs_info,
			     NULL);
	if (rc) {
		dev_info(&vdev->dev, "failed to initialize virtqueues\n");
		return rc;
	}

	for (i = 0; i < VIRTIO_SND_VQ_MAX; ++i)
		snd->queues[i].vqueue = vqs[i];

	/* Allocate events and populate the event queue */
	virtqueue_disable_cb(vqs[VIRTIO_SND_VQ_EVENT]);

	n = virtqueue_get_vring_size(vqs[VIRTIO_SND_VQ_EVENT]);

	snd->event_msgs = kmalloc_array(n, sizeof(*snd->event_msgs),
					GFP_KERNEL);
	if (!snd->event_msgs)
		return -ENOMEM;

	for (i = 0; i < n; ++i)
		virtsnd_event_send(vqs[VIRTIO_SND_VQ_EVENT],
				   &snd->event_msgs[i], false, GFP_KERNEL);

	return 0;
}

/**
 * virtsnd_enable_event_vq() - Enable the event virtqueue.
 * @snd: VirtIO sound device.
 *
 * Context: Any context.
 */
static void virtsnd_enable_event_vq(struct virtio_snd *snd)
{
	struct virtio_snd_queue *queue = virtsnd_event_queue(snd);

	if (!virtqueue_enable_cb(queue->vqueue))
		virtsnd_event_notify_cb(queue->vqueue);
}

/**
 * virtsnd_disable_event_vq() - Disable the event virtqueue.
 * @snd: VirtIO sound device.
 *
 * Context: Any context.
 */
static void virtsnd_disable_event_vq(struct virtio_snd *snd)
{
	struct virtio_snd_queue *queue = virtsnd_event_queue(snd);
	struct virtio_snd_event *event;
	u32 length;
	unsigned long flags;

	if (queue->vqueue) {
		spin_lock_irqsave(&queue->lock, flags);
		virtqueue_disable_cb(queue->vqueue);
		while ((event = virtqueue_get_buf(queue->vqueue, &length)))
			virtsnd_event_dispatch(snd, event);
		spin_unlock_irqrestore(&queue->lock, flags);
	}
}

/**
 * virtsnd_build_devs() - Read configuration and build ALSA devices.
 * @snd: VirtIO sound device.
 *
 * Context: Any context that permits to sleep.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_build_devs(struct virtio_snd *snd)
{
	struct virtio_device *vdev = snd->vdev;
	struct device *dev = &vdev->dev;
	int rc;

	rc = snd_card_new(dev, SNDRV_DEFAULT_IDX1, SNDRV_DEFAULT_STR1,
			  THIS_MODULE, 0, &snd->card);
	if (rc < 0)
		return rc;

	snd->card->private_data = snd;

	strscpy(snd->card->driver, VIRTIO_SND_CARD_DRIVER,
		sizeof(snd->card->driver));
	strscpy(snd->card->shortname, VIRTIO_SND_CARD_NAME,
		sizeof(snd->card->shortname));
	if (dev->parent->bus)
		snprintf(snd->card->longname, sizeof(snd->card->longname),
			 VIRTIO_SND_CARD_NAME " at %s/%s/%s",
			 dev->parent->bus->name, dev_name(dev->parent),
			 dev_name(dev));
	else
		snprintf(snd->card->longname, sizeof(snd->card->longname),
			 VIRTIO_SND_CARD_NAME " at %s/%s",
			 dev_name(dev->parent), dev_name(dev));

	rc = virtsnd_jack_parse_cfg(snd);
	if (rc)
		return rc;

	rc = virtsnd_pcm_parse_cfg(snd);
	if (rc)
		return rc;

	rc = virtsnd_chmap_parse_cfg(snd);
	if (rc)
		return rc;


	if (virtio_has_feature(vdev, VIRTIO_SND_F_CTLS)) {
		rc = virtsnd_kctl_parse_cfg(snd);
		if (rc)
			return rc;
	}

	if (snd->njacks) {
		rc = virtsnd_jack_build_devs(snd);
		if (rc)
			return rc;
	}

	if (snd->nsubstreams) {
		rc = virtsnd_pcm_build_devs(snd);
		if (rc)
			return rc;
	}

	if (snd->nchmaps) {
		rc = virtsnd_chmap_build_devs(snd);
		if (rc)
			return rc;
	}

	if (snd->nkctls) {
		rc = virtsnd_kctl_build_devs(snd);
		if (rc)
			return rc;
	}

#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	rc = vadsp_build_devs(snd->card);
	if (rc)
		return rc;
#endif

#if !IS_ENABLED(CONFIG_SND_VIRTIO_VAFE_NO_USE_CVSD)
	rc = virtsnd_btcvsd_build_devs(snd);
	if (rc)
		dev_info(dev, "build BTCVSD device error: %d\n", rc);
#endif

	return snd_card_register(snd->card);
}

/**
 * virtsnd_validate() - Validate if the device can be started.
 * @vdev: VirtIO parent device.
 *
 * Context: Any context.
 * Return: 0 on success, -EINVAL on failure.
 */
static int virtsnd_validate(struct virtio_device *vdev)
{
	if (!vdev->config->get) {
		dev_info(&vdev->dev, "configuration access disabled\n");
		return -EINVAL;
	}

	if (!virtio_has_feature(vdev, VIRTIO_F_VERSION_1)) {
		dev_info(&vdev->dev,
			"device does not comply with spec version 1.x\n");
		return -EINVAL;
	}

	if (!virtsnd_msg_timeout_ms) {
		dev_info(&vdev->dev, "msg_timeout_ms value cannot be zero\n");
		return -EINVAL;
	}

	if (virtsnd_pcm_validate(vdev))
		return -EINVAL;

	return 0;
}

/**
 * virtsnd_probe() - Create and initialize the device.
 * @vdev: VirtIO parent device.
 *
 * Context: Any context that permits to sleep.
 * Return: 0 on success, -errno on failure.
 */
static int virtsnd_probe(struct virtio_device *vdev)
{
	struct virtio_snd *snd;
	struct device *dev = &vdev->dev;
	unsigned int i;
	int rc;
	int ret;

	pr_info("%s() enter %p\n", __func__, vdev);
	snd = devm_kzalloc(&vdev->dev, sizeof(*snd), GFP_KERNEL);
	if (!snd)
		return -ENOMEM;

	snd->vdev = vdev;
	INIT_LIST_HEAD(&snd->ctl_msgs);
	INIT_LIST_HEAD(&snd->pcm_list);

	vdev->priv = snd;

	for (i = 0; i < VIRTIO_SND_VQ_MAX; ++i)
		spin_lock_init(&snd->queues[i].lock);

	rc = virtsnd_find_vqs(snd);
	if (rc)
		goto on_exit;

	virtio_device_ready(vdev);

#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
	//arch_setup_dma_ops(dev, -1, -1, NULL, 0); //need restore?
#else
	dev->coherent_dma_mask = DMA_BIT_MASK(DMA_ACCESS_DRAM_BIT); //LSB 32 + MSB 9
	dev->dma_mask = &dev->coherent_dma_mask;
	ret = dma_set_mask_and_coherent(dev, DMA_BIT_MASK(DMA_ACCESS_DRAM_BIT));

	if (ret) {
		pr_info("%s() call dma_set_mask_and_coherent return ret = %d\n", __func__, ret);
		return ret;
	}
#endif

	rc = virtsnd_build_devs(snd);
	if (rc) {
		pr_info("%s() virtsnd_build_devs failed\n", __func__);
		goto on_exit;
	}
	virtsnd_enable_event_vq(snd);
#if IS_ENABLED(CONFIG_MTK_VIRT_ADSP)
	rc = create_virt_adsp_device();
	if (rc) {
		pr_info("%s() create_virt_adsp_device failed\n", __func__);
		goto on_exit;
	}

	rc = virt_ipi_alloc_dram(dev);
	if (rc) {
		pr_info("%s() virt_ipi_alloc_dram failed\n", __func__);
		goto on_exit;
	}

	rc = create_virt_ipi_device();
	if (rc) {
		pr_info("%s() create_virt_ipi_device failed\n", __func__);
		goto on_exit;
	}

	rc = virtsnd_allocate_dsp_dump_buffer(snd);
	if (rc) {
		pr_info("%s() virtsnd_allocate_dsp_dump_buffer failed\n", __func__);
		goto on_exit;
	}

#if !IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
	time_virt_addr = dma_alloc_coherent(&snd->vdev->dev, MT6995_MEMIF_NUM * sizeof(uint64_t),
		&dma_handle, GFP_KERNEL);
	if (time_virt_addr != NULL) {
		memset(time_virt_addr, 0, MT6995_MEMIF_NUM * sizeof(uint64_t));
		/* save pcm id android alive time */
		pAliveTimeInfoMem = (uint64_t *)time_virt_addr;
		android_alive_time_memory_set(snd, dma_handle, MT6995_MEMIF_NUM * sizeof(uint64_t));
		dev_info(&snd->vdev->dev, "%s(), virt_addr: %p, phy_addr: 0x%llx\n",
			__func__, time_virt_addr, dma_handle);
	}
#endif

	virtsnd_mbrain_init();
#endif

on_exit:
	if (rc)
		virtsnd_remove(vdev);
	dev_info(&vdev->dev, "%s done %p\n", __func__, vdev);
	return rc;
}

/**
 * virtsnd_remove() - Remove VirtIO and ALSA devices.
 * @vdev: VirtIO parent device.
 *
 * Context: Any context that permits to sleep.
 */
static void virtsnd_remove(struct virtio_device *vdev)
{
	struct virtio_snd *snd = vdev->priv;
	unsigned int i;
	virt_ipi_clear_kctl();
	virt_adsp_clear_query_status_kctl();
	virt_adsp_clear_reg_feature_kctl();

	virtsnd_disable_event_vq(snd);
	virtsnd_ctl_msg_cancel_all(snd);

	if (snd->card)
		snd_card_free(snd->card);

	vdev->config->del_vqs(vdev);
	virtio_reset_device(vdev);

	for (i = 0; snd->substreams && i < snd->nsubstreams; ++i) {
		struct virtio_pcm_substream *vss = &snd->substreams[i];
#if !defined(CONFIG_SND_VIRTIO_MTK_PASSTHROUGH)
		cancel_work_sync(&vss->elapsed_period);
#endif
		virtsnd_pcm_msg_free(vss);
	}

#if !IS_ENABLED(CONFIG_HYPER_YOCTO_UOS)
	if (time_virt_addr != NULL) {
		/* free previous allocate */
		dma_free_coherent(&snd->vdev->dev, MT6995_MEMIF_NUM * sizeof(uint64_t),
			time_virt_addr, dma_handle);
	}
#endif

	destroy_elapse_task((void *)snd);
	kfree(snd->event_msgs);

	virtsnd_mbrain_uninit();
	virtio_unregister_adsp_event_cb();
	virtio_unregister_adsp_ipi_cb();
	virtio_unregister_adsp_virtdsp_cb();
	virtio_unregister_adsp_mbrain_cb();
}

#ifdef CONFIG_PM_SLEEP
/**
 * virtsnd_freeze() - Suspend device.
 * @vdev: VirtIO parent device.
 *
 * Context: Any context.
 * Return: 0 on success, -errno on failure.
 */
// static int virtsnd_freeze(struct virtio_device *vdev)
// {
//	struct virtio_snd *snd = vdev->priv;
//	unsigned int i;

//	virtsnd_disable_event_vq(snd);
//	virtsnd_ctl_msg_cancel_all(snd);

//	vdev->config->del_vqs(vdev);
//	vdev->config->reset(vdev);

//	for (i = 0; i < snd->nsubstreams; ++i)
//		cancel_work_sync(&snd->substreams[i].elapsed_period);

//	kfree(snd->event_msgs);
//	snd->event_msgs = NULL;

//	return 0;
// }

/**
 * virtsnd_restore() - Resume device.
 * @vdev: VirtIO parent device.
 *
 * Context: Any context.
 * Return: 0 on success, -errno on failure.
 */
// static int virtsnd_restore(struct virtio_device *vdev)
// {
//	struct virtio_snd *snd = vdev->priv;
//	int rc;

//	rc = virtsnd_find_vqs(snd);
//	if (rc)
//		return rc;

//	virtio_device_ready(vdev);

//	virtsnd_enable_event_vq(snd);

//	return 0;
// }
#endif /* CONFIG_PM_SLEEP */

static const struct virtio_device_id id_table[] = {
	{ VIRTIO_ID_SOUND, VIRTIO_DEV_ANY_ID },
	{ 0 },
};

static unsigned int features[] = {
	VIRTIO_SND_F_CTLS
};

static struct virtio_driver virtsnd_driver = {
	.driver.name = KBUILD_MODNAME,
	.driver.owner = THIS_MODULE,
	.id_table = id_table,
	.feature_table = features,
	.feature_table_size = ARRAY_SIZE(features),
	.validate = virtsnd_validate,
	.probe = virtsnd_probe,
	.remove = virtsnd_remove,
#ifdef CONFIG_PM_SLEEP
	//.freeze = virtsnd_freeze,
	//.restore = virtsnd_restore,
#endif
};

//module_virtio_driver_thread(virtsnd_driver);
module_virtio_driver(virtsnd_driver);

MODULE_DEVICE_TABLE(virtio, id_table);
MODULE_DESCRIPTION("Virtio sound card driver");
MODULE_LICENSE("GPL");
