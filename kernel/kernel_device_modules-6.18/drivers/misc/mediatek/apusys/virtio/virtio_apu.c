// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#define pr_fmt(fmt) "virtio-apu: " fmt

#include <linux/module.h>
#include <linux/delay.h>
#include <linux/interrupt.h>
#include <linux/platform_device.h>
#include <linux/io.h>
#include <linux/slab.h>
#include <linux/sched/clock.h>
#include <linux/spinlock.h>
#include <linux/virtio.h>
#include <linux/vringh.h>
#include <linux/virtio_ids.h>
#include <linux/virtio_ring.h>
#include <linux/dma-mapping.h>
#include <linux/virtio_config.h>
#include <linux/completion.h>
#include <linux/mailbox_controller.h>
#include <linux/debugfs.h>
#include <linux/workqueue.h>
#include <linux/rbtree.h>

#include <linux/clk.h>

#include "virtio_apu.h"
#include <linux/of_irq.h>
#include <linux/arm-smccc.h>
#include <linux/sched.h>
#include <linux/kthread.h>
#include <uapi/linux/sched/types.h>
#include <linux/errno.h>

#define SMC_FC_NBL_VHM_REQ 0xB4000100
#define SMC_HYP_SECURE_ID     1  /* SMC call for hypervisor */

#define VAPU_DEBUG 0

static struct kthread_worker vapu_worker;
static struct task_struct *vapu_kworker_task;

enum {
	VIRTIO_APU_Q_COMMAND = 0,
	VIRTIO_APU_Q_EVENT = 1,
	VIRTIO_APU_Q_COUNT = 2,
};

enum {
	VIRTIO_APU_CMD_ECHO_SYNC = 0,
	VIRTIO_APU_CMD_ECHO_ASYNC = 1,
	VIRTIO_APU_CMD_START_EVENT = 2,
	VIRTIO_APU_CMD_EVENT_DONE = 3,
};

enum {
	VIRTIO_APU_EVENT_TYPE_NORMAL = 0,
	VIRTIO_APU_EVENT_TYPE_CB = 1,
};

/**
 * Request, Response, and Event protocol for virtio-apu device.
 */
struct virtio_apu_req {
	uint32_t id;
	uint32_t cmd;
	uint8_t data[256];
	union {
		struct apu_mbox_hdr hdr;
	};
};
struct virtio_apu_rsp {
	uint32_t rc;
	uint32_t rsp_type;
	uint8_t data[256];
};
struct virtio_apu_event {
	uint32_t id;
	uint32_t type;
	uint32_t cmd_id;
	union {
		struct virtio_apu_rsp rsp;
		struct apu_mbox_hdr hdr;
	};
};
#define VIRTIO_APU_CMD_MAX 0xFFFFFFFF
/**
 * virtio-apu device.
 */
struct virtio_apu {
	struct virtio_device *vdev;
	struct virtqueue *vqs[VIRTIO_APU_Q_COUNT];
	spinlock_t cmd_lock;
	spinlock_t evt_lock;
	uint32_t cmd_count;
	uint32_t event_count;
	struct dentry *dbg_file;
	struct rb_root cmd_tree;
	int num_hwirq_vq;
	int kick_irq[VIRTIO_APU_Q_COUNT];
	int notify_irq[VIRTIO_APU_Q_COUNT];
	struct kthread_work kthread_cmd_work;
	struct kthread_work kthread_evt_work;
};

/**
 * Callback for asynchronous command call.
 */
typedef void apu_callback_t(struct virtio_apu_rsp *rsp);

/**
 * Command for virtio-apu device.
 */
struct virtio_apu_cmd {
	struct virtio_apu_req req;
	struct virtio_apu_rsp rsp;
	struct completion done;
	struct rb_node node;
	apu_callback_t *cb;
};

static struct virtio_apu *g_apu;
struct virtio_apu_platform_fp *virtio_apu_platform;

static int virtio_apu_echo_async(struct virtio_apu *apu, apu_callback_t *cb, uint32_t cmd_type);

void virtio_apu_set_fp(struct virtio_apu_platform_fp *apu_platform)
{
	if (!apu_platform) {
		pr_info("%s apu_platform is NULL ", __func__);
		return;
	}
	virtio_apu_platform = apu_platform;
}
EXPORT_SYMBOL(virtio_apu_set_fp);

static bool cmd_less(struct rb_node *node, const struct rb_node *parent)
{
	struct virtio_apu_cmd *cmd = container_of(node, struct virtio_apu_cmd, node);
	struct virtio_apu_cmd *cmd_parent = container_of(parent, struct virtio_apu_cmd, node);

	return cmd->req.id < cmd_parent->req.id;
}

static int cmd_cmp(const void *key, const struct rb_node *node)
{
	uint32_t id = *(uint32_t *)key;
	struct virtio_apu_cmd *cmd = container_of(node, struct virtio_apu_cmd, node);

	if (id < cmd->req.id)
		return -1;
	else if (id > cmd->req.id)
		return 1;
	else
		return 0;
}


typedef irqreturn_t (*irq_handler_t)(int irq, void *data);

#define APU_CPU_MASK 1
static void virtio_apu_init_hw_irq(struct virtio_apu *vapu,irq_handler_t handlers[],
					size_t num_vq)
{
	struct device_node *irq_node;
	struct irq_desc *desc;
	int irq;
	int ret;
	int vq_idx;
	cpumask_t mask;

	cpumask_clear(&mask);
	cpumask_set_cpu(APU_CPU_MASK, &mask);

	irq_node = of_find_compatible_node(NULL, NULL, "nbl,virtio_apu_irq");
	if (irq_node == NULL) {
		pr_info("Failed to find nbl,virtio_apu_irq node.\n");
		return;
	}

	vapu->num_hwirq_vq = num_vq;
	for (vq_idx = 0; vq_idx < num_vq; vq_idx++) {
		irq = of_irq_get(irq_node, vq_idx * 2 + 1);
		if(!irq) {
			pr_info("Failed to parse nbl,virtio_apu_irq's hw irq:%d\n", irq);
			return;
		}
		desc = irq_to_desc(irq);
		if(desc == NULL){
			pr_info("Failed to find hw irq desc:%d\n", irq);
			return;
		}

		ret = request_irq(irq, handlers[vq_idx], IRQF_TRIGGER_HIGH,
				  "vritio-apu", vapu);
		if(ret){
			pr_info("Failed to request irq handler: %d\n",ret);
			return;
		}
		vapu->kick_irq[vq_idx] = ret;
		irq_set_affinity_hint(irq, &mask);

		irq = of_irq_get(irq_node, vq_idx * 2);
		if(irq == 0) {
			pr_info("Failed to parse nbl,virtio_apu_irq's notify irq:%d\n", irq);
			return;
		}
		desc = irq_to_desc(irq);
		if(desc == NULL){
			pr_info("Failed to find notify irq desc:%d\n", irq);
			return;
		}
		vapu->notify_irq[vq_idx] = desc->irq_data.hwirq;
	}
}


static void virtio_apu_release_hw_irq(struct virtio_apu *vapu)
{
	int vq_idx;

	for (vq_idx = 0; vq_idx < vapu->num_hwirq_vq; vq_idx++)
		free_irq(vapu->kick_irq[vq_idx], vapu);
}

static void virtio_apu_hw_irq_notify(uint32_t irq)
{
	struct arm_smccc_res res;
	unsigned long r7 = SMC_HYP_SECURE_ID << 16;

	arm_smccc_smc(SMC_FC_NBL_VHM_REQ, 0, irq, 0, 0, 0, 0, r7, &res);
}

static void virtio_apu_notify(struct virtio_apu *vapu, int vqdix)
{
	if(vqdix < VIRTIO_APU_Q_COMMAND || vqdix >= VIRTIO_APU_Q_COUNT )
		return;

	struct virtqueue *vq = vapu->vqs[vqdix];
	int notify_irq = vapu->notify_irq[vqdix];

	if(notify_irq) {
		if(virtqueue_kick_prepare(vq))
			virtio_apu_hw_irq_notify(notify_irq);
	} else {
		virtqueue_kick(vq);
	}
}

static void handle_cmd_callbak(struct virtio_apu *apu, struct virtio_apu_event *evt)
{
	struct rb_node *node;
	struct virtio_apu_cmd *cmd;
	unsigned long flags;

	spin_lock_irqsave(&apu->cmd_lock, flags);
	node = rb_find(&evt->cmd_id, &apu->cmd_tree, cmd_cmp);
	if (node)
		rb_erase(node, &apu->cmd_tree);
	spin_unlock_irqrestore(&apu->cmd_lock, flags);

	if (node) {
		cmd = container_of(node, struct virtio_apu_cmd, node);
		if (cmd->cb)
			cmd->cb(&evt->rsp);
		kfree(cmd);
		cmd = NULL;
	}
}

static void handle_apu_event(struct virtio_apu *apu, struct virtio_apu_event *evt)
{
	switch (evt->type) {
	case VIRTIO_APU_EVENT_TYPE_NORMAL:
		virtio_apu_platform->virtio_apu_handler(evt->hdr);
		virtio_apu_echo_async(g_apu, NULL, VIRTIO_APU_CMD_ECHO_ASYNC);
		break;
	case VIRTIO_APU_EVENT_TYPE_CB:
		handle_cmd_callbak(apu, evt);
		break;
	default:
		pr_info("[FE]Received unknown apu device event(type:%d)\n", evt->type);
	}
}

/* Called from virtio device, in IRQ context */
static void apu_cmd_done(struct virtqueue *vq)
{
	struct virtio_apu *vapu = vq->vdev->priv;

	if(!vapu)
		return;
	kthread_queue_work(&vapu_worker, &vapu->kthread_cmd_work);
}

static void virtio_apu_queue_evt_buffer(struct virtio_apu *apu,
		struct virtio_apu_event *evt)
{
	struct virtqueue *vq = apu->vqs[VIRTIO_APU_Q_EVENT];
	struct scatterlist sg[1];

	sg_init_one(sg, evt, sizeof(*evt));
	evt->id = apu->event_count++;
	virtqueue_add_inbuf(vq, sg, 1, evt, GFP_ATOMIC);
}

/* Called from virtio device, in IRQ context */
static void apu_evt_done(struct virtqueue *vq)
{
	struct virtio_apu *vapu = vq->vdev->priv;

	if(!vapu)
		return;
	kthread_queue_work(&vapu_worker, &vapu->kthread_evt_work);
}

static irqreturn_t virtio_apu_cmd_irq_handler(int irq, void *data)
{
	struct virtio_apu *vapu = data;

	kthread_queue_work(&vapu_worker, &vapu->kthread_cmd_work);
	return IRQ_HANDLED;
}

static irqreturn_t virtio_apu_evt_irq_handler(int irq, void *data)
{
	struct virtio_apu *vapu = data;

	kthread_queue_work(&vapu_worker, &vapu->kthread_evt_work);
	return IRQ_HANDLED;
}

static int fill_apu_evt(struct virtio_apu *apu)
{
	int i;
	struct virtio_apu_event *evts;
	struct virtqueue *vq = apu->vqs[VIRTIO_APU_Q_EVENT];
	size_t nr_evts = vq->num_free;
	unsigned long flags;

	evts = kmalloc_array(nr_evts, sizeof(*evts), GFP_KERNEL);
	if (!evts)
		return -ENOMEM;

	spin_lock_irqsave(&apu->evt_lock, flags);
	for (i = 0; i < nr_evts; i++)
		virtio_apu_queue_evt_buffer(apu, &evts[i]);
	virtio_apu_notify(apu, VIRTIO_APU_Q_EVENT);
	spin_unlock_irqrestore(&apu->evt_lock, flags);

	return 0;
}

static int virtio_apu_queue_cmd_sync(struct virtio_apu *apu,
		struct virtio_apu_cmd *cmd)
{
	int err = -1;
	struct virtqueue *vq = apu->vqs[VIRTIO_APU_Q_COMMAND];
	unsigned long flags;
	struct scatterlist req;
	struct scatterlist rsp;
	struct scatterlist *sgs[2];

	sg_init_one(&req, &cmd->req, sizeof(cmd->req));
	sg_init_one(&rsp, &cmd->rsp, sizeof(cmd->rsp));
	sgs[0] = &req;
	sgs[1] = &rsp;

	spin_lock_irqsave(&apu->cmd_lock, flags);
	cmd->req.id = apu->cmd_count++;
	err = virtqueue_add_sgs(vq, sgs, 1, 1, cmd, GFP_ATOMIC);

	if (err)
		goto failed;

	virtio_apu_notify(apu, VIRTIO_APU_Q_COMMAND);
	spin_unlock_irqrestore(&apu->cmd_lock, flags);

	return 0;

failed:
	spin_unlock_irqrestore(&apu->cmd_lock, flags);
	return err;
}

static int virtio_apu_echo_sync(struct virtio_apu *apu, struct apu_mbox_hdr hdr)
{
	int err = -1;
	struct virtio_apu_cmd *cmd = kzalloc(sizeof(struct virtio_apu_cmd), GFP_KERNEL);

	if (!cmd)
		return -ENOMEM;

	cmd->req.cmd = VIRTIO_APU_CMD_ECHO_SYNC;
	cmd->req.hdr = hdr;
	init_completion(&cmd->done);

	if(!apu)
		goto failed;

	err = virtio_apu_queue_cmd_sync(apu, cmd);

	if (err)
		goto failed;

	wait_for_completion(&cmd->done);

	kfree(cmd);
	cmd = NULL;

	return 0;

failed:
	kfree(cmd);
	cmd = NULL;
	return err;
}

static int virtio_apu_start_event(struct virtio_apu *apu)
{
	int err;
	struct virtio_apu_cmd *cmd = kzalloc(sizeof(struct virtio_apu_cmd), GFP_KERNEL);

	if (!cmd)
		return -ENOMEM;

	cmd->req.cmd = VIRTIO_APU_CMD_START_EVENT;
	init_completion(&cmd->done);

	err = virtio_apu_queue_cmd_sync(apu, cmd);
	if (err)
		goto failed;

	wait_for_completion(&cmd->done);
	kfree(cmd);
	return 0;

failed:
	kfree(cmd);
	return err;
}

static void virtio_apu_async_callback(struct virtio_apu_rsp *rsp)
{
	pr_info("[FE]virtio-apu callback received response(rc:%d data:%s)\n",
		rsp->rc, rsp->data);
}

static int virtio_apu_echo_async(struct virtio_apu *apu,
	apu_callback_t *cb, uint32_t cmd_type)
{
	int err = -1;
	struct virtqueue *vq = apu->vqs[VIRTIO_APU_Q_COMMAND];
	unsigned long flags;
	struct scatterlist req;
	struct scatterlist *sgs[1];
	struct virtio_apu_cmd *cmd = kzalloc(sizeof(struct virtio_apu_cmd), GFP_ATOMIC);

	if (!cmd)
		return -ENOMEM;

	sg_init_one(&req, &cmd->req, sizeof(cmd->req));
	sgs[0] = &req;

	cmd->req.cmd = cmd_type;
	//strcpy((char *)cmd->req.data, "Hello world!");
	init_completion(&cmd->done);
	cmd->cb = cb;

	spin_lock_irqsave(&apu->cmd_lock, flags);
	cmd->req.id = apu->cmd_count++;
	err = virtqueue_add_sgs(vq, sgs, 1, 0, cmd, GFP_ATOMIC);
	if (err)
		goto failed;

	rb_add(&cmd->node, &apu->cmd_tree, cmd_less);
	virtio_apu_notify(apu, VIRTIO_APU_Q_COMMAND);
	spin_unlock_irqrestore(&apu->cmd_lock, flags);

	return 0;

failed:
	spin_unlock_irqrestore(&apu->cmd_lock, flags);
	kfree(cmd);
	cmd = NULL;
	return err;
}

static int apu_debugfs_open(struct inode *inode, struct file *file)
{
	return single_open(file, NULL, inode->i_private);
}

static ssize_t apu_debugfs_write(struct file *file,
				const char __user *usr_buf,
				size_t size, loff_t *ppos)
{
	struct virtio_apu *priv;
	int rv, val;
	struct seq_file *sfile;

	if (*ppos != 0)
		return -EINVAL;

	rv = kstrtoint_from_user(usr_buf, size, 0, &val);
	if (rv)
		return rv;

	sfile = file->private_data;
	priv = sfile->private;

	switch(val) {
	case VIRTIO_APU_CMD_ECHO_SYNC:
		break;
	case VIRTIO_APU_CMD_ECHO_ASYNC:
		rv = virtio_apu_echo_async(priv, virtio_apu_async_callback,
						VIRTIO_APU_CMD_ECHO_ASYNC);
		break;
	case VIRTIO_APU_CMD_START_EVENT:
		rv = virtio_apu_start_event(priv);
		break;
	default:
		rv = -EINVAL;
	}

	if (rv)
		return rv;

	return size;
}

int virtio_apu_ipi_send(struct apu_mbox_hdr hdr)
{
	int ret = 0;

	if (g_apu == NULL)
		return -ENOMEM;

	ret = virtio_apu_echo_sync(g_apu, hdr);
	return ret;
}
EXPORT_SYMBOL(virtio_apu_ipi_send);


static void virtio_apu_cmd_work(struct kthread_work *work)
{
	struct virtio_apu *apu = container_of(work, struct virtio_apu, kthread_cmd_work);
	unsigned long flags;
	unsigned int len;
	struct rb_node *node;
	struct virtio_apu_cmd *cmd;
	struct virtqueue *vq = apu->vqs[VIRTIO_APU_Q_COMMAND];
	struct sched_param param = { .sched_priority = MAX_RT_PRIO - 51 };

	if(current->policy != SCHED_FIFO || current->rt_priority != param.sched_priority) {
		int err = sched_setscheduler(current, SCHED_FIFO, &param);

		if (err)
			pr_info("Failed to set scheduler for cmd kthread work, err=%d\n", err);
	}
#if VAPU_DEBUG
	pr_info("%s : %s : %d pri (%d,%d,%d,%d)\n", __func__,
			current->comm, current->pid, current->prio,
			current->static_prio, current->normal_prio, current->rt_priority);
#endif

	spin_lock_irqsave(&apu->cmd_lock, flags);
	do {
		virtqueue_disable_cb(vq);
		while ((cmd = virtqueue_get_buf(vq, &len)) != NULL){
			if (cmd->rsp.rsp_type == VIRTIO_APU_CMD_MAX ) {
				complete(&cmd->done);
				continue;
			}
			if (cmd->req.cmd == VIRTIO_APU_CMD_ECHO_ASYNC) {
				node = rb_find(&cmd->req.id, &apu->cmd_tree, cmd_cmp);
				if (node) {
					rb_erase(node, &apu->cmd_tree);
					kfree(cmd);
					cmd = NULL;
				}
			}
		}
		if (unlikely(virtqueue_is_broken(vq)))
			break;
		} while (!virtqueue_enable_cb(vq));

	spin_unlock_irqrestore(&apu->cmd_lock, flags);
}

static void virtio_apu_evt_work(struct kthread_work *work)
{
	struct virtio_apu *apu = container_of(work, struct virtio_apu, kthread_evt_work);
	unsigned long flags;
	unsigned int len;
	struct virtio_apu_event *evt;
	struct virtqueue *vq = apu->vqs[VIRTIO_APU_Q_EVENT];
	struct sched_param param = { .sched_priority = MAX_RT_PRIO - 51 };

	if(current->policy != SCHED_FIFO || current->rt_priority != param.sched_priority) {
		int err = sched_setscheduler(current, SCHED_FIFO, &param);

		if (err)
			pr_info("Failed to set scheduler for evt kthread work, err=%d\n", err);
	}
#if VAPU_DEBUG
	pr_info("%s : %s : %d pri (%d,%d,%d,%d)\n", __func__,
		current->comm, current->pid, current->prio,
		current->static_prio, current->normal_prio, current->rt_priority);
#endif

	spin_lock_irqsave(&apu->evt_lock, flags);
	do {
		virtqueue_disable_cb(vq);
		while ((evt = virtqueue_get_buf(vq, &len)) != NULL) {
			if(evt->type == VIRTIO_APU_EVENT_TYPE_NORMAL)
				handle_apu_event(apu, evt);
			virtio_apu_queue_evt_buffer(apu, evt);
		}
		if (unlikely(virtqueue_is_broken(vq)))
			break;
	} while (!virtqueue_enable_cb(vq));

	spin_unlock_irqrestore(&apu->evt_lock, flags);
}

static const struct file_operations apu_debugfs_ops = {
	.owner = THIS_MODULE,
	.open = apu_debugfs_open,
	.write = apu_debugfs_write,
};

static int virtio_apu_probe(struct virtio_device *vdev)
{
	struct virtqueue_info vq_info[VIRTIO_APU_Q_COUNT] = {
		{
			.name = "command",
		    .callback = apu_cmd_done,
			.ctx = false,
		},
		{
			.name = "event",
			.callback = apu_evt_done,
			.ctx = false,
		}
	};
	irq_handler_t hwirq_vq_handlers[] = {
		virtio_apu_cmd_irq_handler,
		virtio_apu_evt_irq_handler,
	};

	// const char *names[VIRTIO_APU_Q_COUNT] = { "command", "event" };
	struct virtio_apu *apu;
	int err = -EINVAL;

	apu = kzalloc(sizeof(*apu), GFP_KERNEL);
	if (!apu)
		return -ENOMEM;

	apu->vdev = vdev;
	vdev->priv = apu;
	g_apu = apu;
	spin_lock_init(&apu->cmd_lock);
	spin_lock_init(&apu->evt_lock);
	apu->event_count = 0;
	apu->cmd_tree = RB_ROOT;

	kthread_init_work(&apu->kthread_cmd_work, virtio_apu_cmd_work);
	kthread_init_work(&apu->kthread_evt_work, virtio_apu_evt_work);
	virtio_apu_init_hw_irq(apu, hwirq_vq_handlers, VIRTIO_APU_Q_COUNT);

	err = virtio_find_vqs(vdev, VIRTIO_APU_Q_COUNT, apu->vqs, vq_info, NULL);
	if (err)
		goto err;
	virtio_device_ready(vdev);
	fill_apu_evt(apu);

	apu->dbg_file = debugfs_create_file("virtio-apu", 0220, NULL, apu,
					    &apu_debugfs_ops);

	dev_info(&vdev->dev, "virtio-apu initialized\n");
	return 0;
err:
	dev_warn(&vdev->dev, "virtio-apu probe failed:%d\n", err);

	if (apu->vdev)
		vdev->config->del_vqs(apu->vdev);
	kfree(apu);
	return err;
}

static void virtio_apu_remove(struct virtio_device *vdev)
{
	struct virtio_apu *apu = vdev->priv;
	struct rb_node *n;
	struct virtio_apu_cmd *cmd;
	unsigned long flags;

	vdev->config->reset(vdev);
	vdev->vringh_config->del_vrhs(apu->vdev);
	virtio_apu_release_hw_irq(apu);
	vdev->config->del_vqs(apu->vdev);
	kthread_flush_worker(&vapu_worker);
	if (vapu_kworker_task)
		kthread_stop(vapu_kworker_task);

	debugfs_remove_recursive(apu->dbg_file);

	spin_lock_irqsave(&apu->cmd_lock, flags);
	while((n = rb_first(&apu->cmd_tree)) != NULL) {
		cmd = container_of(n, struct virtio_apu_cmd, node);
		rb_erase(n, &apu->cmd_tree);
		kfree(cmd);
	}
	spin_unlock_irqrestore(&apu->cmd_lock, flags);

	kfree(apu);
}

#define VIRTIO_SUBSYSTEM_ID_MTK_APU        111

static struct virtio_device_id id_table[] = {
	{ VIRTIO_SUBSYSTEM_ID_MTK_APU, VIRTIO_DEV_ANY_ID },
	{ 0 },
};

#define VIRTIO_APU_F_ECHO_MSG 0

static unsigned int features[] = {
		VIRTIO_APU_F_ECHO_MSG,
};

static struct virtio_driver virtio_apu_driver = {
	.feature_table = features,
	.feature_table_size = ARRAY_SIZE(features),
	.driver.name = KBUILD_MODNAME,
	.driver.owner = THIS_MODULE,
	.id_table = id_table,
	.probe = virtio_apu_probe,
	.remove = virtio_apu_remove,
};

static int __init virtio_apu_init(void)
{
	int err;

	kthread_init_worker(&vapu_worker);
	vapu_kworker_task = kthread_run(kthread_worker_fn, &vapu_worker, "vapu_worker");

	err = register_virtio_driver(&virtio_apu_driver);
	if (err < 0) {
		pr_err("Error %d registering virtio apu driver\n",
		       err);
		goto unregister;
	}

	return 0;
unregister:
	unregister_virtio_driver(&virtio_apu_driver);
	return err;
}

static void __exit virtio_apu_fini(void)
{
	unregister_virtio_driver(&virtio_apu_driver);
}

module_init(virtio_apu_init);
module_exit(virtio_apu_fini);

MODULE_DESCRIPTION("VIRTIO apu Driver");
MODULE_LICENSE("GPL");
