// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#include <linux/init.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/kthread.h>
#include <linux/fs.h>
#include <linux/uaccess.h>
#include <linux/wait.h>
#include <linux/sched.h>
#include <linux/delay.h>
#include <linux/mutex.h>
#include <linux/ioctl.h>
#include <linux/device.h>
#include <linux/cdev.h>
#include <linux/kfifo.h>
#include <linux/workqueue.h>
#include <linux/platform_device.h>
#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/slab.h>

#include "videogo_driver.h"
#include "videogo_public.h"
#include "videogo_utils.h"
#include "videogo_service_utils.h"
#include "videogo_policy_table.h"
#include "videogo_sysfs.h"

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
#include "eas/group.h"
#endif


static DECLARE_WAIT_QUEUE_HEAD(passive_wq);

static DECLARE_WAIT_QUEUE_HEAD(controller_wq);
static atomic_t controller_wq_ready;

struct workqueue_struct *delayed_wq;
#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
static atomic_t cgrp_cnt;
#endif


static struct task_struct *active_thread;

static LIST_HEAD(passive_workqueue);
//static struct list_head inst_list[MAX_CODEC_TYPE];
struct list_head inst_list[CODEC_TYPE_COUNT] = {
	LIST_HEAD_INIT(inst_list[VDEC]),
	LIST_HEAD_INIT(inst_list[VENC])
};
EXPORT_SYMBOL(inst_list);
//static LIST_HEAD(transcoding_list);
static DEFINE_MUTEX(passive_workqueue_mutex);
struct mutex inst_list_mutex[CODEC_TYPE_COUNT] = {
		__MUTEX_INITIALIZER(inst_list_mutex[VDEC]),
		__MUTEX_INITIALIZER(inst_list_mutex[VENC]) };
//static int inst_list_length[MAX_CODEC_TYPE] = {0};

static int major_num;
static struct class *videogo_class;
static struct device *videogo_device;
static struct cdev videogo_cdev;
static const char * const media_names[] = {
	"mediaserver",
	"mediaserver64",
};
#define MEDIA_NAMES_COUNT ARRAY_SIZE(media_names)

atomic_t reset_loom;
EXPORT_SYMBOL(reset_loom);

int isTranscoding;
EXPORT_SYMBOL(isTranscoding);

atomic_t isSCHint[VGO_HINT_TYPE_COUNT];
EXPORT_SYMBOL(isSCHint);

int match_fps_count[CODEC_TYPE_COUNT] = {0};
EXPORT_SYMBOL(match_fps_count);

int over_fps_count[CODEC_TYPE_COUNT] = {0};
EXPORT_SYMBOL(over_fps_count);

int alive_count[CODEC_TYPE_COUNT] = {0};
EXPORT_SYMBOL(alive_count);

static int videogo_probe(struct platform_device *pdev)
{
	int ret;
	struct device_node *np = pdev->dev.of_node;

	if (!np) {
		mtk_vgo_err("Device node is NULL\n");
		return -ENODEV;
	}

	ret = parse_policy_table(np);
	if (ret)
		mtk_vgo_err("Failed to parse policy-table from dts");

	ret = parse_scenario_table(np);
	if (ret)
		mtk_vgo_err("Failed to parse scenario-table from dts");

	if (scenario_table[VGO_VP_LOOM].policy_params[VGO_CPUCORE_MIN_0][0] == 0)
		scenario_table[VGO_VP_LOOM].policy_params[VGO_CPUCORE_MIN_0][0] = (clusters[0].cpu_count + 1) / 2;

	dts_gpu_min_opp_val = scenario_table[VGO_TRANS].policy_params[VGO_GPU_FREQ_MIN][0];
	return 0;
}

static void videogo_remove(struct platform_device *pdev)
{
}

static const struct of_device_id videogo_of_match[] = {
	{ .compatible = "mediatek,videogo", },
	{}
};
MODULE_DEVICE_TABLE(of, videogo_of_match);

static struct platform_driver videogo_driver = {
	.probe = videogo_probe,
	.remove = videogo_remove,
	.driver = {
		.name = "videogo",
		.of_match_table = videogo_of_match,
	},
};

static void videogo_vcodec_send_fn(int iotype, void *data)
{
	struct data_entry *entry;

	entry = kmalloc(sizeof(*entry), GFP_KERNEL);
	if (!entry)
		return;

	entry->type = iotype;

	switch(iotype) {
	case VGO_RECV_INSTANCE_INC:
	case VGO_RECV_INSTANCE_DEC:
		entry->data = kmalloc(sizeof(struct inst_init_data), GFP_KERNEL);
		if (!entry->data) {
			kfree(entry);
			return;
		}
		memcpy(entry->data, data, sizeof(struct inst_init_data));
		break;
	case VGO_RECV_RUNNING_UPDATE:
		entry->data = kmalloc(sizeof(struct inst_data), GFP_KERNEL);
		if (!entry->data) {
			kfree(entry);
			return;
		}
		memcpy(entry->data, data, sizeof(struct inst_data));
		break;
	case VGO_RECV_STATE_OPEN:
		entry->data = kmalloc(sizeof(struct inst_task_data), GFP_KERNEL);
		if (!entry->data) {
			kfree(entry);
			return;
		}
		memcpy(entry->data, data, sizeof(struct inst_task_data));
		break;
	default:
		mtk_vgo_err("type: %d not support", iotype);
		kfree(entry);
		return;
	}

	mutex_lock(&passive_workqueue_mutex);
	list_add_tail(&entry->list, &passive_workqueue);
	mutex_unlock(&passive_workqueue_mutex);

	wake_up_interruptible(&passive_wq);
}

static bool is_pid_in_process_name(int pid, const char * const *name_list, int name_count)
{
	struct task_struct *task;
	bool result = false;
	int i;

	rcu_read_lock();
	task = find_task_by_vpid(pid);
	if (task) {
		for(i = 0; i < name_count; i++) {
			if (!strncmp(task->comm, name_list[i], TASK_COMM_LEN)) {
				result = true;
				break;
			}
		}
		mtk_vgo_debug("pid: %d -> name: %s (matched:%d)", pid, task->comm, result);
	} else
		mtk_vgo_debug("pid: %d not found", pid);
	rcu_read_unlock();

	return result;
}

static int is_transcoding(struct inst_node *info0, enum codec_type type)
{
	struct inst_node *info1, *tmp;
	enum codec_type list_type = abs(CODEC_TYPE_COUNT - type - 1);
	enum TranscodingDetectResult ret = TRANSCODING_NONE;

	if (is_pid_in_process_name(info0->caller_pid, media_names, MEDIA_NAMES_COUNT))
		return ret;

	// Check has the same caller_pid of venc from vdec list
	// One VENC(info0) can be paired with multiple VDECs(info1)
	list_for_each_entry_safe(info1, tmp, &inst_list[list_type], list) {
		if (info1->caller_pid == info0->caller_pid) {
			// abnormal oprate, it means best effort mode
			if (info1->oprate > 960 || info0->oprate > 960)
				ret = TRANSCODING_OPRATE_HIGH;

			// oprate is 0, it means best effort mode
			// Need to avoid Vilte Scenario
			if (info1->oprate == 0 && info0->oprate == 0) {
				// Could be Vilte Scenario
				// TODO: Need to check by ViLTE Scenario Hints
				if (info0->width * info0->height * info0->oprate_avdvfs >
					MAX_VILTE_RES)
					ret = TRANSCODING_EXCEED_VILTE_MAX_RES;
			}

			// Special Case, for Jianying
			if (info1->oprate == 0 && info0->oprate >= 120)
				ret = TRANSCODING_JIANYING_SPECIAL;

			if (info1->oprate_avdvfs != 0 && info0->oprate_avdvfs != 0) {
				if (info0->oprate != 0 && (info0->oprate_avdvfs - info0->oprate > 20))
					ret = TRANSCODING_VENC_AVDVFS_HIGH;
				if (info1->oprate != 0 && (info1->oprate_avdvfs - info1->oprate > 20))
					ret = TRANSCODING_VDEC_AVDVFS_HIGH;
			}
		}

		if (ret) {
			mtk_vgo_info("[%d][%s] caller=%d, Case=%d (%d %d) (%d %d)", info0->ctx_id,
				info0->inst_type ? "VENC" : "VDEC",
				info0->caller_pid, ret,
				info0->oprate, info0->oprate_avdvfs,
				info1->oprate, info1->oprate_avdvfs);
			break;
		}
	}

	return ret;
}

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
static void videogo_work_handler(struct work_struct *work)
{
	struct vgo_delay_work *vgowork = container_of(to_delayed_work(work),
										struct vgo_delay_work, delayed_work);

	switch(vgowork->type) {
	case VGO_REL_CGRP:
		if (atomic_cmpxchg(&cgrp_cnt, 1, 0) == 1)
			group_set_cgroup_colocate(CGRP_FG, -1);
		else
			atomic_dec(&cgrp_cnt);
		break;
	default:
		break;
	}


	kvfree(vgowork);
}

static void videogo_send_delay_work(enum work_type type, unsigned int delay_ms, struct inst_task_data *info)
{
	struct vgo_delay_work *work =
		kvzalloc(sizeof(struct vgo_delay_work), GFP_KERNEL);

	if (!work)
		return;

	work->type = type;
	work->inst_type = info->inst_type;
	work->ctx_id = info->ctx_id;

	INIT_DELAYED_WORK(&work->delayed_work, videogo_work_handler);

	if (!queue_delayed_work(delayed_wq, &work->delayed_work, msecs_to_jiffies(delay_ms)))
		kvfree(work);
}
#endif

static void videogo_scenario_checker(size_t table_size)
{
	int i, j, pid;
	bool perf_active = false;

	// 1. check performance scenario is active
	for (i = 0; i < table_size; i++) {
		struct vgo_scenario *sc = &scenario_table[i];

		if (sc->is_perf && sc->id != VGO_VCODEC_PERF &&
			sc->enable && sc->check_func && sc->check_func()) {
			perf_active = true;
			break;
		}
	}
	mtk_vgo_debug("table_size: %zu, perf_active: %d", table_size, perf_active);
	for (i = 0; i < table_size; i++) {
		struct vgo_scenario *sc = &scenario_table[i];
		bool active = false;

		if (sc->check_func == NULL)
			continue;
		if (sc->enable && sc->check_func())
			active = true;
		// low power scenario only be active without performance scenario
		if ((sc->id == VGO_VP_LOOM || sc->id == VGO_VP) && perf_active)
			active = false;

		// process proc_func（special calcualte or force to reset）
		if (active && sc->proc_func)
			sc->proc_func(sc);

		for (j = 0; j < VGO_POLICY_COUNT; j++) {
			pid = sc->policy_ids[j];

			if (pid == VGO_POLICY_END)
				break;
			mtk_vgo_debug("sc: %s, pid: %d, sc->active:%d, active:%d", sc->name, pid, sc->active, active);
			struct vgo_policy *cfg = &policy_table[pid];
			int *vals = sc->policy_params[pid];
			// only process set/unset when changing active state
			if (active && sc->policy_enable[pid]) {
				if (!sc->policy_set[pid]) {
					cfg->set_func(sc->id, cfg->id, cfg->param_cnt, vals, cfg->name);
					sc->policy_set[pid] = true;
				}
			} else {
				if (sc->policy_set[pid]) {
					cfg->unset_func(sc->id, cfg->id, cfg->name);
					sc->policy_set[pid] = false;
				}
			}
		}
		// update active for next check
		sc->active = active;
	}
}

static int videogo_process_data(int iotype, void *data)
{
	struct inst_node *info0, *tmp;
	int ret = 0;

	if (iotype == VGO_RECV_INSTANCE_INC) {
		struct inst_init_data *init_data = (struct inst_init_data *)data;
		int type = init_data->inst_type;

		if (type < 0 || type >= CODEC_TYPE_COUNT) {
			mtk_vgo_err("Invalid inst_type: [%d] %d", init_data->ctx_id, init_data->inst_type);
			return -EINVAL;
		}
		mtk_vgo_debug("[%d][%d] VGO_RECV_INSTANCE_INC: caller:%d, alive:%d", init_data->ctx_id,
			init_data->inst_type, init_data->caller_pid, alive_count[type]);
		info0 = kmalloc(sizeof(*info0), GFP_KERNEL);
		if (!info0)
			return -ENOMEM;

		info0->inst_type = type;
		info0->ctx_id = init_data->ctx_id;
		info0->caller_pid = init_data->caller_pid;
		info0->fourcc = init_data->fourcc;
		info0->oprate = init_data->oprate;
		info0->oprate_vgo = 0;
		info0->sec_mode = init_data->sec_mode;
		info0->decode_mode = init_data->decode_mode;
		info0->fps_state = VGO_FPS_STATE_UNKNOW;

		if ((init_data->width > 0 && init_data->width < INT_MAX) &&
			(init_data->height > 0 && init_data->height < INT_MAX)) {
			info0->width = init_data->width;
			info0->height = init_data->height;
		} else {
			kfree(info0);
			return -EINVAL;
		}

		memset(info0->hw_proc_time, 0, sizeof(info0->hw_proc_time));
		info0->post_proc_time = 0;
		INIT_LIST_HEAD(&info0->list);

		mutex_lock(&inst_list_mutex[type]);
		list_add(&info0->list, &inst_list[type]);

		alive_count[type]++;
		mtk_vgo_info("[%d][%d] INC oprate:%d %d TARGET_FPS:%llu", init_data->ctx_id,
			init_data->inst_type, info0->oprate, info0->oprate_avdvfs, TARGET_FPS);
		if (type == VDEC && info0->oprate) {
			if (info0->oprate <= TARGET_FPS) {
				match_fps_count[type]++;
				info0->fps_state = VGO_FPS_STATE_MATCH;
			} else {
				over_fps_count[type]++;
				info0->fps_state = VGO_FPS_STATE_OVER;
			}
		}
		mutex_unlock(&inst_list_mutex[type]);

		if (!isTranscoding && type == VENC)
			isTranscoding = is_transcoding(info0, type);

		if (info0->decode_mode == V4L2_VDEC_DECODE_MODE_LOW_LATENCY_DECODE)
			lowlatencydec_count++;
		if (info0->sec_mode)
			sec_count[type]++;

		reset_margin_history();
	} else if (iotype == VGO_RECV_INSTANCE_DEC) {
		struct inst_init_data *inst_data = (struct inst_init_data *)data;
		int type = inst_data->inst_type;

		if (type < 0 || type >= CODEC_TYPE_COUNT) {
			mtk_vgo_err("Invalid inst_type: [%d] %d", inst_data->ctx_id, inst_data->inst_type);
			return -EINVAL;
		}
		mtk_vgo_debug("[%d][%d] VGO_RECV_INSTANCE_DEC: alive: %d",
			inst_data->ctx_id, inst_data->inst_type, alive_count[type]);
		mutex_lock(&inst_list_mutex[type]);

		list_for_each_entry_safe(info0, tmp, &inst_list[type], list) {
			if (info0->ctx_id != inst_data->ctx_id)
				continue;
			if (info0->inst_type != type)
				continue;

			alive_count[type]--;
			mtk_vgo_info("[%d][%d] DEC oprate:%d %d TARGET_FPS:%llu", inst_data->ctx_id,
				 inst_data->inst_type, info0->oprate, info0->oprate_avdvfs, TARGET_FPS);
			if (type == VDEC) {
				if (info0->fps_state == VGO_FPS_STATE_MATCH)
					match_fps_count[type]--;
				else if (info0->fps_state == VGO_FPS_STATE_OVER)
					over_fps_count[type]--;
				info0->fps_state = VGO_FPS_STATE_UNKNOW;
			}

			if (info0->decode_mode == V4L2_VDEC_DECODE_MODE_LOW_LATENCY_DECODE)
				lowlatencydec_count--;
			if (info0->sec_mode)
				sec_count[type]--;

			list_del(&info0->list);
			kfree(info0);
			break;
		}
		mutex_unlock(&inst_list_mutex[type]);

		if (type == VENC && isTranscoding) {
			int remain = clear_session_ctx(inst_data->caller_pid);

			isTranscoding = (remain > 0);
			mtk_vgo_debug("After clear, remaining transcoding sessions: %d", remain);
		}

		reset_margin_history();
	} else if (iotype == VGO_RECV_RUNNING_UPDATE) {
		struct inst_data *run_data = (struct inst_data *)data;
		struct inst_node *target_inst_info = NULL;
		int type = run_data->inst_type;

		if (type < 0 || type >= CODEC_TYPE_COUNT) {
			mtk_vgo_err("Invalid inst_type: [%d] %d", run_data->ctx_id, run_data->inst_type);
			return -EINVAL;
		}
		mutex_lock(&inst_list_mutex[type]);
		list_for_each_entry_safe(info0, tmp, &inst_list[type], list) {
			if (info0->ctx_id != run_data->ctx_id)
				continue;
			if (info0->inst_type != type)
				continue;

			info0->oprate_avdvfs = run_data->oprate;
			memcpy(info0->hw_proc_time, run_data->hw_proc_time,
				   sizeof(info0->hw_proc_time));
			target_inst_info = info0;

			if (type == VDEC) {
				int old_state = info0->fps_state;
				int new_state =
					TARGET_FPS_CHECKER(info0->oprate_avdvfs, TARGET_FPS, 10) ?
					VGO_FPS_STATE_MATCH : VGO_FPS_STATE_OVER;
				if (old_state != new_state) {
					if (old_state == VGO_FPS_STATE_MATCH)
						match_fps_count[type]--;
					else if (old_state == VGO_FPS_STATE_OVER)
						over_fps_count[type]--;
					if (new_state == VGO_FPS_STATE_MATCH)
						match_fps_count[type]++;
					else if (new_state == VGO_FPS_STATE_OVER)
						over_fps_count[type]++;

					info0->fps_state = new_state;
				}
			}
		}
		mutex_unlock(&inst_list_mutex[type]);

		if (target_inst_info != NULL) {
			if (!isTranscoding && type == VENC)
				isTranscoding = is_transcoding(target_inst_info, type);

			int target_fps = target_inst_info->oprate;

			if (!target_inst_info->oprate_vgo && !target_fps) {
				target_inst_info->oprate_vgo = target_inst_info->oprate_avdvfs;
				target_fps = target_inst_info->oprate_vgo;
				mtk_vgo_info("[%d][%d] init oprate_vgo to %d",
					target_inst_info->ctx_id, target_inst_info->inst_type,
					target_inst_info->oprate_vgo);
			}

			if (target_inst_info->oprate_vgo != target_inst_info->oprate_avdvfs) {
				target_inst_info->oprate_vgo = target_inst_info->oprate_avdvfs;
				mtk_vgo_info("[%d][%d] update oprate_vgo to %d",
					target_inst_info->ctx_id, target_inst_info->inst_type,
					target_inst_info->oprate_avdvfs);
			}

			if (!target_fps)
				target_fps = target_inst_info->oprate_vgo;

			if (!isTranscoding &&
				TARGET_FPS_CHECKER(target_inst_info->oprate_avdvfs, target_fps, -10)) {
				mtk_vgo_info("[%d][%d] FPS is lower, disable vp-loom (%d <= %d)",
					target_inst_info->ctx_id, target_inst_info->inst_type,
					target_inst_info->oprate_avdvfs, target_fps);
				target_inst_info->oprate_vgo = 0;
				atomic_set(&reset_loom, 1);
			}

			mtk_vgo_info("[%d][%d] oprate_avdvfs:%d oprate:%d hw_proc_time:%d %d %d",
				target_inst_info->ctx_id, target_inst_info->inst_type,
				target_inst_info->oprate_avdvfs, target_inst_info->oprate,
				target_inst_info->hw_proc_time[0], target_inst_info->hw_proc_time[1],
				target_inst_info->hw_proc_time[2]);
		} else
			mtk_vgo_err("[%d][%d] Cannot find Inst", run_data->ctx_id, run_data->inst_type);
	} else if (iotype == VGO_RECV_STATE_OPEN) {
		struct inst_task_data *task_data = (struct inst_task_data *)data;

		mtk_vgo_debug("[%d][%d] VGO_RECV_STATE_OPEN", task_data->ctx_id, task_data->inst_type);
		mutex_lock(&video_task_mutex);
		video_task.worker_tgid[task_data->inst_type] = task_data->worker_tgid;
		video_task.ipi_recv_tgid[task_data->inst_type] = task_data->ipi_recv_tgid;
		video_task.c2_tgid = task_data->c2_tgid;
		mutex_unlock(&video_task_mutex);

#if IS_ENABLED(CONFIG_MTK_SCHED_GROUP_AWARE)
//		if (mtk_vgo_cgroup_colocate) {
			if (atomic_cmpxchg(&cgrp_cnt, 0, 1) == 0) {
				mtk_vgo_debug("acq cgroup_colocate");
				group_set_cgroup_colocate(CGRP_FG, 0);
			} else
				atomic_inc(&cgrp_cnt);
			videogo_send_delay_work(VGO_REL_CGRP, 200, task_data);
//		}
#endif
	}

	return ret;
}

static int videogo_passive_fn(void *arg)
{
	struct data_entry *entry;
	int ret = 0;

	while(!kthread_should_stop()) {
		ret = wait_event_interruptible(passive_wq, !list_empty(&passive_workqueue) ||
				kthread_should_stop());

		if (ret < 0) {
			mtk_vgo_info("wait event return=%d", ret);
			continue;
		}

		if (kthread_should_stop())
			break;

		mutex_lock(&passive_workqueue_mutex);
		while(!list_empty(&passive_workqueue)) {

			entry = list_first_entry(&passive_workqueue, struct data_entry, list);
			videogo_process_data(entry->type, entry->data);

			list_del(&entry->list);
			kfree(entry->data);
			kfree(entry);
		}
		mutex_unlock(&passive_workqueue_mutex);

		mtk_vgo_debug("Notify controller_wq");
		// if need to notify controller thread
		atomic_inc(&controller_wq_ready);
		wake_up_interruptible(&controller_wq);
	}

	return 0;
}

static int videogo_controller_fn(void *arg)
{
	int ret = 0;

	while(!kthread_should_stop()) {
		ret = wait_event_interruptible(controller_wq,
				 atomic_read(&controller_wq_ready) > 0 || kthread_should_stop());

		if (ret < 0) {
			mtk_vgo_info("wait event return=%d", ret);
			continue;
		}

		if (kthread_should_stop())
			break;
		atomic_dec(&controller_wq_ready);

		videogo_scenario_checker(VGO_SCENARIO_COUNT);
	}
	return 0;
}

static int videogo_open(struct inode *inode, struct file *file)
{
	return 0;
}

static int videogo_release(struct inode *inode, struct file *file)
{
	return 0;
}

static long videogo_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	int ret;
	struct inst_data_user data;
	struct vgo_powerhal_msg msg;
	struct VGOCommand vgocmd;

	switch (cmd) {
	case VGO_IOCTL_SET_PROCTIME:
		if (copy_from_user(&data, (struct inst_data_user __user *)arg, sizeof(data))) {
			mtk_vgo_err("VGO_IOCTL_SET_PROCTIME: copy_from_user is fail");
			return -EFAULT;
		}
		mtk_vgo_debug("Recv data: ctx_id=%d, avg=%d, max=%d, min=%d, count=%d",
				data.ctx_id, data.avg_proc_time, data.max_proc_time,
				data.min_proc_time, data.count);
		break;
	case VGO_IOCTL_GET:
		ret = videogo_service_get(&msg);
		if (ret != 0)
			return -EFAULT;
		if (copy_to_user((struct vgo_powerhal_msg __user *)arg,
					 &msg, sizeof(msg))) {
			return -EFAULT;
		}
		break;
	case VGO_IOCTL_NOTIFY_SC:
		if (copy_from_user(&vgocmd, (int __user *)arg, sizeof(vgocmd))) {
			mtk_vgo_err("VGO_IOCTL_NOTIFY_SC: copy_from_user is fail");
			return -EFAULT;
		}

		if (vgocmd.command < 0 || vgocmd.command > VGO_COMMAND_TYPE_COUNT) {
			mtk_vgo_err("VGO_IOCTL_NOTIFY_SC: invalid command value");
			return -EINVAL;
		}

		if (vgocmd.hint_type < 0 || vgocmd.hint_type >= ARRAY_SIZE(isSCHint)) {
			mtk_vgo_err("VGO_IOCTL_NOTIFY_SC: invalid hint_type value");
			return -EINVAL;
		}
		mtk_vgo_debug("VGO_IOCTL_NOTIFY_SC: %d, %d, %d, %d",
			vgocmd.command, vgocmd.pid, vgocmd.hint_type, vgocmd.duration);

		atomic_set(&isSCHint[vgocmd.hint_type], vgocmd.command);
		atomic_inc(&controller_wq_ready);
		wake_up_interruptible(&controller_wq);

		break;
	default:
		return -EFAULT;
	}

	return 0;
}

static const struct file_operations fops = {
	.open = videogo_open,
	.release = videogo_release,
	.unlocked_ioctl = videogo_ioctl,
};

/*
 * driver initialization entry point
 */
static struct task_struct *passive_thread;
static struct task_struct *controller_thread;

static int __init videogo_init(void)
{
	int ret, i;
	dev_t dev;

	videogo_sysfs_init();
	init_waitqueue_head(&passive_wq);
	init_waitqueue_head(&controller_wq);
	mutex_init(&passive_workqueue_mutex);
	mutex_init(&video_task_mutex);

	mtk_vgo_info("videogo: _init");

	cpu_usage_init();
	cluster_classify();
	init_margin_history();

	for (i = 0; i < VGO_HINT_TYPE_COUNT; i++)
		atomic_set(&isSCHint[i], 0);

	ret = platform_driver_register(&videogo_driver);
	if (ret)
		mtk_vgo_err("Filed to register videogo driver: %d", ret);

	ret = register_chrdev(0, DEVICE_NAME, &fops);
	if (ret < 0) {
		mtk_vgo_err("Failed to register character device:%s", DEVICE_NAME);
		return ret;
	}
	major_num = ret;

	cdev_init(&videogo_cdev, &fops);
	videogo_cdev.owner = THIS_MODULE;

	dev = MKDEV(major_num, 0);
	ret = cdev_add(&videogo_cdev, dev, 1);
	if (ret <0) {
		unregister_chrdev(major_num, DEVICE_NAME);
		mtk_vgo_err("Adding cdev failed with:%d", ret);
		return ret;
	}

	videogo_class = class_create(CLASS_NAME);
	if (IS_ERR(videogo_class)) {
		unregister_chrdev(major_num, DEVICE_NAME);
		mtk_vgo_err("videogo: Failed to register device class:%s", CLASS_NAME);
		return PTR_ERR(videogo_class);
	}

	videogo_device = device_create(videogo_class, NULL,
						 MKDEV(major_num, 0), NULL, DEVICE_NAME);
	if (IS_ERR(videogo_device)) {
		class_destroy(videogo_class);
		unregister_chrdev(major_num, DEVICE_NAME);
		mtk_vgo_err("Failed to create the device:%s", DEVICE_NAME);
		return PTR_ERR(videogo_device);
	}

	passive_thread = kthread_run(videogo_passive_fn, NULL, "videogo_passive");
	if (IS_ERR(passive_thread)) {
		mtk_vgo_err("Failed to create videogo_passive thread");
		return PTR_ERR(passive_thread);
	}

	controller_thread = kthread_run(videogo_controller_fn, NULL, "videogo_controller");
	if (IS_ERR(controller_thread)) {
		mtk_vgo_err("Failed to create videogo_controller thread");
		kthread_stop(passive_thread);
		return PTR_ERR(controller_thread);
	}

	mtk_vcodec_vgo_send(VGO_SEND_UPDATE_FN, videogo_vcodec_send_fn);

	delayed_wq = create_workqueue("videogo_delayed_wq");

	mtk_vgo_info("videogo: module loaded");

	return 0;
}

/*
 * driver exit point
 */
static void videogo_exit(void)
{
	struct inst_node *info, *tmp;
	int i;

	kthread_stop(passive_thread);
	kthread_stop(controller_thread);

	if (active_thread != NULL)
		kthread_stop(active_thread);

    // Clean instance list
	for (i = 0; i < CODEC_TYPE_COUNT; i++) {
		mutex_lock(&inst_list_mutex[i]);
		list_for_each_entry_safe(info, tmp, &inst_list[i], list) {
			list_del(&info->list);
			kfree(info);
		}
		mutex_unlock(&inst_list_mutex[i]);
	}

	// Clean passive_workqueue
	mutex_lock(&passive_workqueue_mutex);
	while(!list_empty(&passive_workqueue)) {
		struct data_entry *entry;

		entry = list_first_entry(&passive_workqueue, struct data_entry, list);

		list_del(&entry->list);
		kfree(entry->data);
		kfree(entry);
	}
	mutex_unlock(&passive_workqueue_mutex);

	destroy_workqueue(delayed_wq);

	device_destroy(videogo_class, MKDEV(major_num, 0));
	class_unregister(videogo_class);
	class_destroy(videogo_class);
	cdev_del(&videogo_cdev);
	unregister_chrdev(major_num, DEVICE_NAME);

	platform_driver_unregister(&videogo_driver);
	cpu_usage_exit();
	videogo_sysfs_exit();
}

module_init(videogo_init);
module_exit(videogo_exit);

MODULE_DESCRIPTION("MEDIATEK Module VIDEOGO driver");
MODULE_AUTHOR("Mediatek");
MODULE_LICENSE("GPL");
