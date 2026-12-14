// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/fs.h>
#include <linux/slab.h>

#include <linux/of_platform.h>
#include <linux/platform_device.h>
#include <mbraink_modules_ops_def.h>
#include "mbraink_v6995_memory.h"
#include "mbraink_v6995_systeminfo.h"

#include <swpm_module_psp.h>
#include <dvfsrc-mb.h>
#include <mtk_cm_mgr_mt6995.h>

#include <slbc_sdk.h>
#include <slbc_ops.h>
#include <linux/kthread.h>
#include <linux/sched/task.h>
#include <linux/delay.h>
#include <linux/vmalloc.h>

#include <dvfsrc-vsmr.h>
#include <mtk_qos_share.h>
#include <mmqos.h>

#if IS_ENABLED(CONFIG_MTK_DRAMC)
#include <soc/mediatek/dramc.h>
#endif /* CONFIG_MTK_DRAMC */

#include <mtk_heap.h>

#define MAX_DMABUF_TRACE_NUM MAX_DMABUF_DATA_NUM
#define MAX_DMABUF_SLOT_NUM 2
#define DMABUF_ALLOC_TIMEOUT_US 2000 //us
#define DMABUF_ALLOC_TIMEOUT_R_US 3000 //us
#define DMABUF_RED_CD_DURAION 1000 //ms
#define ABS_DIFF(a, b)  ((a) > (b) ? (a) - (b) : (b) - (a))

struct dmabuf_event_item {
	struct list_head list;
	int slotId;
	int type;
};

struct device *mbraink_v6995_device;
static struct task_struct *mbraink_slbc_thread;
static struct mbraink_v6995_slbc_info *slbc_info;
unsigned int slbc_period_ms = 10000;
unsigned int slbc_upload_cnt = 1000;
static DEFINE_MUTEX(mbraink_slbc_lock);

/*spinlock for mbraink dmabuf provider tracelist*/
static DEFINE_SPINLOCK(dmabuf_trace_lock);
/*Please make sure that memory dmabuf trace list is protected by spinlock*/
struct mbraink_dmabuf_cache_sync_info
	mbraink_dmabuf_tracelist_data[MAX_DMABUF_SLOT_NUM][MAX_DMABUF_TRACE_NUM];
unsigned int dmabuf_idx;
unsigned int dmabuf_slot;
unsigned int dmabuf_alloc_timeout_us = DMABUF_ALLOC_TIMEOUT_US;
unsigned int dmabuf_alloc_timeout_r_us = DMABUF_ALLOC_TIMEOUT_R_US;
unsigned long long dmabuf_r_timestamp;
static bool dmabuf_cachesync_enable;

static struct task_struct *mb_dmabuf_evt_thread;
static LIST_HEAD(dmabuf_event_queue);
static DEFINE_SPINLOCK(dmabuf_queue_lock);
static DECLARE_WAIT_QUEUE_HEAD(dmabuf_event_wait);
static bool mb_dmabuf_thread_stop;

static void mbraink_dmabuf_data_send(int slotId, int type)
{
	char netlink_buf[NETLINK_EVENT_MESSAGE_SIZE] = {'\0'};
	int n = 0;
	int pos = 0;
	int idx = 0;
	int valid_count = 0;

	if (MAX_DMABUF_MB_ORDER != DMABUF_MBRAIN_ORDER)
		return;

	for (idx = 0; idx < MAX_DMABUF_TRACE_NUM; idx++) {
		if (mbraink_dmabuf_tracelist_data[slotId][idx].dirty) {
			if (valid_count % 8 == 0) {
				pos = 0;
				n = snprintf(netlink_buf,
						NETLINK_EVENT_MESSAGE_SIZE, "%s ",
						NETLINK_EVENT_DMABUF_NOTIFY);
				if (n < 0 || n >= NETLINK_EVENT_MESSAGE_SIZE)
					break;
				pos += n;
			}

			n = snprintf(netlink_buf + pos, NETLINK_EVENT_MESSAGE_SIZE - pos,
				"%d:%llu:%u:%llu:%llu:%llu:%u:%u:%u:%u:%u:%u:%u ",
				mbraink_dmabuf_tracelist_data[slotId][idx].pid,
				mbraink_dmabuf_tracelist_data[slotId][idx].size,
				mbraink_dmabuf_tracelist_data[slotId][idx].uncached,
				mbraink_dmabuf_tracelist_data[slotId][idx].time_start,
				mbraink_dmabuf_tracelist_data[slotId][idx].allocate_duration,
				mbraink_dmabuf_tracelist_data[slotId][idx].cache_sync_duration,
				mbraink_dmabuf_tracelist_data[slotId][idx].order_available[0],
				mbraink_dmabuf_tracelist_data[slotId][idx].order_available[1],
				mbraink_dmabuf_tracelist_data[slotId][idx].order_available[2],
				mbraink_dmabuf_tracelist_data[slotId][idx].order_allocated[0],
				mbraink_dmabuf_tracelist_data[slotId][idx].order_allocated[1],
				mbraink_dmabuf_tracelist_data[slotId][idx].order_allocated[2],
				mbraink_dmabuf_tracelist_data[slotId][idx].fetch_order0);
			if (n < 0 || n >= NETLINK_EVENT_MESSAGE_SIZE - pos)
				break;
			pos += n;

			valid_count++;
			if (valid_count % 8 == 0)
				mbraink_netlink_send_msg(netlink_buf);
		}
	}

	if (valid_count % 8 != 0)
		mbraink_netlink_send_msg(netlink_buf);

	memset(mbraink_dmabuf_tracelist_data[slotId], 0,
			sizeof(struct mbraink_dmabuf_cache_sync_info) * MAX_DMABUF_TRACE_NUM);

	//For Red light Notify
	if (type == 1) {
		n = snprintf(netlink_buf,
				NETLINK_EVENT_MESSAGE_SIZE, "%s",
				NETLINK_EVENT_DMABUF_R_NOTIFY);
		if (n < 0 || n >= NETLINK_EVENT_MESSAGE_SIZE)
			return;
		mbraink_netlink_send_msg(netlink_buf);
	}

}

static int dmabuf_enqueue_event(int slotId, int type)
{
	struct dmabuf_event_item *eventItem;
	unsigned long flags;

	eventItem = kmalloc(sizeof(*eventItem), GFP_ATOMIC);
	if (!eventItem)
		return -ENOMEM;

	eventItem->slotId = slotId;
	eventItem->type = type;

	spin_lock_irqsave(&dmabuf_queue_lock, flags);
	list_add_tail(&eventItem->list, &dmabuf_event_queue);
	spin_unlock_irqrestore(&dmabuf_queue_lock, flags);

	wake_up_interruptible(&dmabuf_event_wait);

	return 0;
}

static void dmabuf_process_event(struct dmabuf_event_item *eventItem)
{
	if (eventItem != NULL)
		mbraink_dmabuf_data_send(eventItem->slotId, eventItem->type);
}

static bool is_dmabuf_evt_queue_empty(void)
{
	bool empty;
	unsigned long flags;

	spin_lock_irqsave(&dmabuf_queue_lock, flags);
	empty = list_empty(&dmabuf_event_queue);
	spin_unlock_irqrestore(&dmabuf_queue_lock, flags);

	return empty;
}

static struct dmabuf_event_item *dmabuf_evt_dequeue_event(void)
{
	struct dmabuf_event_item *eventItem = NULL;
	unsigned long flags;

	spin_lock_irqsave(&dmabuf_queue_lock, flags);
	if (!list_empty(&dmabuf_event_queue)) {
		eventItem = list_first_entry(&dmabuf_event_queue, struct dmabuf_event_item, list);
		list_del(&eventItem->list);
	}
	spin_unlock_irqrestore(&dmabuf_queue_lock, flags);

	return eventItem;
}

static int dmabuf_evt_thread_func(void *data)
{
	struct dmabuf_event_item *eventItem;

	while (!kthread_should_stop() && !mb_dmabuf_thread_stop) {
		wait_event_interruptible(dmabuf_event_wait,
					 !is_dmabuf_evt_queue_empty() ||
					 kthread_should_stop() ||
					 mb_dmabuf_thread_stop);

		if (kthread_should_stop() || mb_dmabuf_thread_stop)
			break;

		while ((eventItem = dmabuf_evt_dequeue_event()) != NULL) {
			dmabuf_process_event(eventItem);
			kfree(eventItem);
		}
	}

	return 0;
}

void mbraink_memory_dmabuf_cb(struct dmabuf_mbrain *debug_data);
void mbraink_memory_dmabuf_cb(struct dmabuf_mbrain *debug_data)
{
	unsigned long flags;
	int idx = 0;
	int slot = 0;
	int i = 0;
	int type = 0;

	if ((!debug_data) || (dmabuf_cachesync_enable == false))
		return;

	if (debug_data->allocate_duration <= dmabuf_alloc_timeout_us)
		return;

	if (!spin_trylock_irqsave(&dmabuf_trace_lock, flags))
		return;

	if (debug_data->allocate_duration > dmabuf_alloc_timeout_us) {

		slot = dmabuf_slot;
		idx = dmabuf_idx;

		mbraink_dmabuf_tracelist_data[slot][idx].dirty = true;
		mbraink_dmabuf_tracelist_data[slot][idx].pid = debug_data->pid;
		mbraink_dmabuf_tracelist_data[slot][idx].size = debug_data->size;
		mbraink_dmabuf_tracelist_data[slot][idx].uncached = debug_data->uncached;
		mbraink_dmabuf_tracelist_data[slot][idx].time_start = debug_data->time_start;
		mbraink_dmabuf_tracelist_data[slot][idx].allocate_duration =
						debug_data->allocate_duration;
		mbraink_dmabuf_tracelist_data[slot][idx].cache_sync_duration =
						debug_data->cache_sync_duration;
		for (i = 0; i < MAX_DMABUF_MB_ORDER; i++) {
			mbraink_dmabuf_tracelist_data[slot][idx].order_available[i] =
						debug_data->order_available[i];
			mbraink_dmabuf_tracelist_data[slot][idx].order_allocated[i] =
						debug_data->order_allocated[i];
		}
		mbraink_dmabuf_tracelist_data[slot][idx].fetch_order0 =
						debug_data->fetch_order0;
		dmabuf_idx++;

		if ((dmabuf_idx == MAX_DMABUF_TRACE_NUM) ||
		((debug_data->allocate_duration > dmabuf_alloc_timeout_r_us) &&
		(ABS_DIFF(debug_data->time_start, dmabuf_r_timestamp) > DMABUF_RED_CD_DURAION))) {

			type = (debug_data->allocate_duration > dmabuf_alloc_timeout_r_us) ? 1 : 0;
			dmabuf_r_timestamp =
				(debug_data->allocate_duration > dmabuf_alloc_timeout_r_us) ?
					debug_data->time_start : dmabuf_r_timestamp;

			if (dmabuf_enqueue_event(slot, type) != 0) {
				memset(mbraink_dmabuf_tracelist_data[slot], 0,
					sizeof(struct mbraink_dmabuf_cache_sync_info)
						* MAX_DMABUF_TRACE_NUM);
			}
			dmabuf_idx = 0;
			dmabuf_slot = (slot == 0) ? 1 : 0;
		}

	}

	spin_unlock_irqrestore(&dmabuf_trace_lock, flags);
}

static ssize_t mbraink_platform_dmabuf_info_show(struct device *dev,
						struct device_attribute *attr,
						char *buf)
{
	int n = 0;

	n = snprintf(buf, PAGE_SIZE,
		"alloc_timeout_us = %u, alloc_timeout_r_us = %u, enable(%d)\n",
		dmabuf_alloc_timeout_us,
		dmabuf_alloc_timeout_r_us,
		dmabuf_cachesync_enable);

	return n;
}

static ssize_t mbraink_platform_dmabuf_info_store(struct device *dev,
						struct device_attribute *attr,
						const char *buf,
						size_t count)
{
	unsigned int command;
	int retSize = 0;
	unsigned int value = 0;
	int i = 0;

	retSize = sscanf(buf, "%u %u", &command, &value);
	if (retSize == -1)
		return 0;

	pr_info("%s: Get Command (%u), value (%u)\n",
		__func__,
		command,
		value);

	if (command == 1)
		dmabuf_alloc_timeout_us = value;
	else if (command == 2)
		dmabuf_alloc_timeout_r_us = value;
	else if (command == 3)
		dmabuf_cachesync_enable = (bool)value;
	else if (command == 4)
		for (i = 0; i < MAX_DMABUF_TRACE_NUM; i++) {
			pr_info("s(%d %d)(%d %d %llu)(%u %llu %llu %llu)(%u %u %u)(%u %u %u)(%u)\n",
				dmabuf_slot, i,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].dirty,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].pid,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].size,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].uncached,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].time_start,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].allocate_duration,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].cache_sync_duration,
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].order_available[0],
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].order_available[1],
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].order_available[2],
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].order_allocated[0],
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].order_allocated[1],
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].order_allocated[2],
				mbraink_dmabuf_tracelist_data[dmabuf_slot][i].fetch_order0);
		}

	return count;
}
static DEVICE_ATTR_RW(mbraink_platform_dmabuf_info);

static int mbraink_v6995_memory_getDmabufCacheSyncInfo(
		struct mbraink_dmabuf_cache_sync_data *dmabuf_data_buffer)
{
	unsigned long flags;
	int slot = 0;
	int idx = 0;

	memset(dmabuf_data_buffer, 0, sizeof(struct mbraink_dmabuf_cache_sync_data));

	spin_lock_irqsave(&dmabuf_trace_lock, flags);

	slot = dmabuf_slot;
	idx = dmabuf_idx;

	//copy data
	dmabuf_data_buffer->dmabuf_count = idx;
	memcpy(dmabuf_data_buffer->drv_data,
			mbraink_dmabuf_tracelist_data[slot],
			sizeof(struct mbraink_dmabuf_cache_sync_info) * MAX_DMABUF_TRACE_NUM);

	memset(mbraink_dmabuf_tracelist_data[slot], 0,
			sizeof(struct mbraink_dmabuf_cache_sync_info) * MAX_DMABUF_TRACE_NUM);
	dmabuf_idx = 0;
	dmabuf_slot = (slot == 0) ? 1 : 0;

	spin_unlock_irqrestore(&dmabuf_trace_lock, flags);

	return 0;
}

static int mbraink_v6995_memory_getDramHWInfo(struct mbraink_memory_dramHwInfo *pMemoryDramHwInfo)
{
	int ret = 0, i = 0;
	struct device_node *dn = NULL;
	struct platform_device *pdev = NULL;
	struct dramc_dev_t *dramc_dev_ptr;
	struct mr_info_t *mr_info_ptr;
	int totalSize = 0;

	if (pMemoryDramHwInfo == NULL) {
		pr_notice("pMemoryDramHwInfo is NULL");
		ret = -1;
		goto End;
	}

	/* get dram info node */
	dn = of_find_node_by_name(NULL, "dramc");
	if (!dn) {
		ret = -ENOMEM;
		pr_info("Find dramc node failed!\n");
		goto End;
	}
	pdev = of_find_device_by_node(dn);
	of_node_put(dn);
	if (!pdev) {
		ret = -ENODEV;
		pr_info("dramc is not ready\n");
		goto End;
	}

	/* Get dramc dev info */
	dramc_dev_ptr = (struct dramc_dev_t *)platform_get_drvdata(pdev);
	if (!dramc_dev_ptr){
		ret = -ENOMEM;
		pr_info("find dramc dev ptr failed\n");
		goto End;
	}
	mr_info_ptr = dramc_dev_ptr->mr_info_ptr;

	if (!mr_info_ptr) {
		ret = -1;
		pMemoryDramHwInfo->dram_mr_total = 0;
		pr_info("find dramc mr prt failed\n");
		goto End;
	}

	totalSize = (dramc_dev_ptr->mr_cnt > MAX_DRAM_MR_NUM) ?
		MAX_DRAM_MR_NUM : dramc_dev_ptr->mr_cnt;

	/* Get dram mr info */
	pMemoryDramHwInfo->dram_mr_total = totalSize;
	for (i = 0; i < totalSize; i++) {
		pMemoryDramHwInfo->dramMrInfo[i].mr_index = mr_info_ptr[i].mr_index;
		pMemoryDramHwInfo->dramMrInfo[i].mr_value = mr_info_ptr[i].mr_value;
	}

	/* get dramc dev info */
	pMemoryDramHwInfo->dram_type = dramc_dev_ptr->dram_type;

End:
	return ret;
}

static int mbraink_v6995_memory_getDdrInfo(struct mbraink_memory_ddrInfo *pMemoryDdrInfo)
{
	int ret = 0;
	int i, j;
	int32_t ddr_freq_num = 0, ddr_bc_ip_num = 0;
	int32_t ddr_freq_check = 0, ddr_bc_ip_check = 0;

	struct ddr_act_times *ddr_act_times_ptr = NULL;
	struct ddr_sr_pd_times *ddr_sr_pd_times_ptr = NULL;
	struct ddr_ip_bc_stats *ddr_ip_stats_ptr = NULL;
	uint32_t record_cnt = 0;
	int32_t retV = 0;

	if (pMemoryDdrInfo == NULL) {
		pr_notice("pMemoryDdrInfo is NULL");
		ret = -1;
		goto End;
	}

	ddr_freq_num = get_ddr_freq_num();
	ddr_bc_ip_num = get_ddr_data_ip_num();

	ddr_act_times_ptr = kmalloc_array(ddr_freq_num, sizeof(struct ddr_act_times), GFP_KERNEL);
	if (!ddr_act_times_ptr) {
		ret = -1;
		goto End;
	}

	ddr_sr_pd_times_ptr = kmalloc(sizeof(struct ddr_sr_pd_times), GFP_KERNEL);
	if (!ddr_sr_pd_times_ptr) {
		ret = -1;
		goto End;
	}

	ddr_ip_stats_ptr = kmalloc_array(ddr_bc_ip_num,
								sizeof(struct ddr_ip_bc_stats),
								GFP_KERNEL);
	if (!ddr_ip_stats_ptr) {
		ret = -1;
		goto End;
	}

	for (i = 0; i < ddr_bc_ip_num; i++)
		ddr_ip_stats_ptr[i].bc_stats = kmalloc_array(ddr_freq_num,
								sizeof(struct ddr_bc_stats),
								GFP_KERNEL);
	for (i = 0; i < 2; i++) {
		retV = sync_latest_data();
		if (retV == SWPM_PSP_SUCCESS)
			break;
		pr_notice("%s(%d), (%d) retV(%d) sync latest data again\n",
			__func__, __LINE__, i, retV);
	}

	get_ddr_act_times(ddr_freq_num, ddr_act_times_ptr);
	get_ddr_sr_pd_times(ddr_sr_pd_times_ptr);
	get_ddr_freq_data_ip_stats(ddr_bc_ip_num, ddr_freq_num, ddr_ip_stats_ptr);
	get_data_record_number(&record_cnt);

	if (ddr_freq_num > MAX_DDR_FREQ_NUM) {
		pr_notice("ddr_freq_num over (%d)", MAX_DDR_FREQ_NUM);
		ddr_freq_check = MAX_DDR_FREQ_NUM;
	} else
		ddr_freq_check = ddr_freq_num;

	if (ddr_bc_ip_num > MAX_DDR_IP_NUM) {
		pr_notice("ddr_bc_ip_num over (%d)", MAX_DDR_IP_NUM);
		ddr_bc_ip_check = MAX_DDR_IP_NUM;
	} else
		ddr_bc_ip_check = ddr_bc_ip_num;

	pMemoryDdrInfo->srTimeInMs = ddr_sr_pd_times_ptr->sr_time;
	pMemoryDdrInfo->pdTimeInMs = ddr_sr_pd_times_ptr->pd_time;
	pMemoryDdrInfo->totalDdrFreqNum = ddr_freq_check;
	pMemoryDdrInfo->totalDdrIpNum = ddr_bc_ip_check;

	for (i = 0; i < ddr_freq_check; i++) {
		pMemoryDdrInfo->ddrActiveInfo[i].freqInMhz =
			ddr_act_times_ptr[i].freq;
		pMemoryDdrInfo->ddrActiveInfo[i].totalActiveTimeInMs =
			ddr_act_times_ptr[i].active_time;
		for (j = 0; j < ddr_bc_ip_check; j++) {
			pMemoryDdrInfo->ddrActiveInfo[i].totalIPActiveTimeInMs[j] =
				ddr_ip_stats_ptr[j].bc_stats[i].value;
		}
	}

	pMemoryDdrInfo->updateCnt = record_cnt;

End:
	if (ddr_act_times_ptr != NULL)
		kfree(ddr_act_times_ptr);

	if (ddr_sr_pd_times_ptr != NULL)
		kfree(ddr_sr_pd_times_ptr);

	if (ddr_ip_stats_ptr != NULL) {
		for (i = 0; i < ddr_bc_ip_num; i++) {
			if (ddr_ip_stats_ptr[i].bc_stats != NULL)
				kfree(ddr_ip_stats_ptr[i].bc_stats);
		}
		kfree(ddr_ip_stats_ptr);
	}

	return ret;
}

#if IS_ENABLED(CONFIG_DEVICE_MODULES_SCSI_UFS_MEDIATEK)

int ufs2mbrain_event_notify(struct ufs_mbrain_event *event)
{
	char netlink_buf[NETLINK_EVENT_MESSAGE_SIZE] = {'\0'};
	int n __maybe_unused = 0;

	if (!event) {
		pr_info("[%s] event is null\n", __func__);
		return -1;
	}

	n = snprintf(netlink_buf, NETLINK_EVENT_MESSAGE_SIZE,
		"%s:%d:%d:%llu:%d:%d:%d",
		NETLINK_EVENT_UFS_NOTIFY,
		(unsigned int)event->ver,
		(unsigned int)event->data->event,
		(unsigned long long)event->data->mb_ts,
		(unsigned int)event->data->val,
		(unsigned int)event->data->gear_rx,
		(unsigned int)event->data->gear_tx
	);

	if (n < 0 || n > NETLINK_EVENT_MESSAGE_SIZE)
		pr_info("%s : snprintf error n = %d\n", __func__, n);
	else
		mbraink_netlink_send_msg(netlink_buf);

	return 0;
}

#endif

static int mbraink_v6995_memory_getMdvInfo(struct mbraink_memory_mdvInfo  *pMemoryMdv)
{
	int ret = 0;
	int i = 0;
	struct mtk_dvfsrc_header srcHeader;

	if (pMemoryMdv == NULL) {
		ret = -1;
		goto End;
	}

	if (MAX_MDV_SZ != MAX_DATA_SIZE) {
		pr_notice("mdv data sz mis-match");
		ret = -1;
		goto End;
	}

	memset(&srcHeader, 0, sizeof(struct mtk_dvfsrc_header));
	dvfsrc_get_data(&srcHeader);
	pMemoryMdv->mid = srcHeader.module_id;
	pMemoryMdv->ver = srcHeader.version;
	pMemoryMdv->pos = srcHeader.data_offset;
	pMemoryMdv->size = srcHeader.data_length;
	for (i = 0; i < MAX_MDV_SZ; i++)
		pMemoryMdv->raw[i] = srcHeader.data[i];

End:
	return ret;
}

static int mbraink_v6995_get_ufs_info(struct mbraink_ufs_info  *ufs_info)
{
	int ret = 0;
#if IS_ENABLED(CONFIG_DEVICE_MODULES_SCSI_UFS_MEDIATEK)
	struct ufs_mbrain_dev_info mb_dev_info;
	struct device_node *phy_node = NULL;
	struct platform_device *phy_pdev = NULL;
#endif

	if (ufs_info == NULL) {
		ret = -1;
		goto End;
	}

#if IS_ENABLED(CONFIG_DEVICE_MODULES_SCSI_UFS_MEDIATEK)

	if (mbraink_v6995_device) {
		memset(&mb_dev_info, 0, sizeof(struct ufs_mbrain_dev_info));
		phy_node = of_parse_phandle(mbraink_v6995_device->of_node, "ufsnotify", 0);
		if (phy_node) {
			phy_pdev = of_find_device_by_node(phy_node);
			if (phy_pdev) {
				ret = ufs_mb_get_info(phy_pdev, &mb_dev_info);
				if (ret == 0) {
					if (mb_dev_info.model)
						memcpy(ufs_info->model,
						    mb_dev_info.model, SCSI_MODEL_LEN);

					if (mb_dev_info.rev)
						memcpy(ufs_info->rev,
						    mb_dev_info.rev, SCSI_REV_LEN);
				}
			}
		}
	}
#endif

End:
	return ret;
}

static int mbraink_v6995_memory_getEmiInfo(struct mbraink_memory_emiInfo *pMemoryEmiInfo)
{
	int i;
	int32_t emi_freq_num = 0;
	int ret = 0;
	struct freq_duration *emi_duration_ptr = NULL;
	uint32_t record_cnt = 0;
	int32_t retV = 0;
	int32_t emi_freq_check = 0;

	emi_freq_num = get_emi_freq_num();

	emi_duration_ptr = kmalloc_array(emi_freq_num, sizeof(struct freq_duration), GFP_KERNEL);
	if (!emi_duration_ptr) {
		ret = -1;
		goto End;
	}

	for (i = 0; i < 2; i++) {
		retV = sync_latest_data();
		if (retV == SWPM_PSP_SUCCESS)
			break;
		pr_notice("%s(%d), (%d) retV(%d) sync latest data again\n",
			__func__, __LINE__, i, retV);
	}

	get_emi_freq_duration(emi_freq_num, emi_duration_ptr);
	get_data_record_number(&record_cnt);

	if (emi_freq_num > MAX_EMI_FREQ_NUM) {
		pr_notice("emi_freq_num over (%d)", MAX_EMI_FREQ_NUM);
		emi_freq_check = MAX_EMI_FREQ_NUM;
	} else
		emi_freq_check = emi_freq_num;

	for (i = 0; i < emi_freq_check; i++) {
		pMemoryEmiInfo->emiActiveInfo[i].freqInMhz =
			emi_duration_ptr[i].freq;
		pMemoryEmiInfo->emiActiveInfo[i].totalActiveTimeInMs =
			emi_duration_ptr[i].duration;
	}

	pMemoryEmiInfo->totalEmiFreqNum = emi_freq_check;
	pMemoryEmiInfo->updateCnt = record_cnt;

End:

	if (emi_duration_ptr != NULL)
		kfree(emi_duration_ptr);

	return ret;
}

static int mbraink_v6995_memory_getCmProfileInfo
	(struct mbraink_memory_cmProfileInfo *pCmProfileInfo)
{
	int i;
	struct cm_profile_info cmProfInfo;
	int ret = 0;
	int32_t cm_profile_check = 0;

	if (pCmProfileInfo == NULL)	{
		pr_info("(%s)cm profile is null\n", __func__);
		return -1;
	}

	memset(&cmProfInfo, 0x00, sizeof(struct cm_profile_info));
	ret = cm_profile_get_bw(&cmProfInfo);
	if (ret != 0) {
		pr_info("(%s) get cm profile fail\n", __func__);
		return ret;
	}

	if (CM_WRAP_EMI_MAX > MAX_CM_WRAP_NUM)
		cm_profile_check = MAX_CM_WRAP_NUM;
	else
		cm_profile_check = CM_WRAP_EMI_MAX;

	for (i = 0; i < cm_profile_check; i++)
		pCmProfileInfo->info[i] = cmProfInfo.info[i];

	pCmProfileInfo->totalCmWrapNum = cm_profile_check;
	pCmProfileInfo->updateCnt = cmProfInfo.update_cnt;

	return ret;
}

static int mbraink_v6995_memory_getVsmrInfo(struct mbraink_memory_vsmrInfo  *pMemoryVsmr)
{
	int ret = 0;
	int i = 0;
	struct mtk_vsmr_header vsmrHeader;

	if (pMemoryVsmr == NULL) {
		ret = -1;
		goto End;
	}

	if (MAX_VSMR_SZ != MAX_VSMR_DATA_SIZE) {
		pr_notice("vsmr data sz mis-match");
		ret = -1;
		goto End;
	}

	memset(&vsmrHeader, 0, sizeof(struct mtk_vsmr_header));
	vsmr_get_data(&vsmrHeader);
	pMemoryVsmr->mid = vsmrHeader.module_id;
	pMemoryVsmr->ver = vsmrHeader.version;
	pMemoryVsmr->pos = vsmrHeader.data_offset;
	pMemoryVsmr->size = vsmrHeader.data_length;
	pMemoryVsmr->timer = vsmrHeader.timer;
	pMemoryVsmr->vsmr_support = vsmrHeader.vsmr_support;
	pMemoryVsmr->total_size = MAX_VSMR_DATA_SIZE;
	pMemoryVsmr->level_size = 16;
	pMemoryVsmr->vt_size = MAX_VSMR_DATA_SIZE/16;

	for (i = 0; i < MAX_VSMR_SZ; i++)
		pMemoryVsmr->raw[i] = vsmrHeader.last_data[i];

End:
	return ret;
}

static int mbraink_v6995_memory_getCmVoteInfo(struct mbraink_memory_cmVoteInfo *pCmVoteInfo)
{
	int i, j = 0;
	struct cm_vote_info cmVoteInfo;
	int ret = 0;

	memset(&cmVoteInfo, 0x00, sizeof(struct cm_vote_info));
	if (pCmVoteInfo == NULL) {
		pr_info("(%s)cm vote is null\n", __func__);
		return -1;
	}

	if (CPU_NUM > MAX_CM_CPU_NUM || CM_SPLIT > MAX_CM_SPLIT) {
		pr_info("(%s) check cm vote struct fail\n", __func__);
		return -1;
	}

	ret = cm_profile_get_vote(&cmVoteInfo);
	if (ret != 0) {
		pr_info("(%s) get cm vote fail\n", __func__);
		return ret;
	}

	for (i = 0; i < CPU_NUM; i++) {
		for (j = 0; j < CM_SPLIT; j++)
			pCmVoteInfo->info[i][j] = cmVoteInfo.info[i][j];
	}

	return ret;
}
/*
static int mbraink_v6995_memory_getCPUQosInfo
	(struct mbraink_memory_cpuQosInfo  *pMemoryCpuQos)
{
	int ret = 0;
	int i = 0;
	struct mtk_qos_mbrain_data mtkQosData;

	if (pMemoryCpuQos == NULL) {
		ret = -1;
		goto End;
	}

	if (mbraink_v6995_pmic_read() != MT6661_RESERVED_VAL) {
		pMemoryCpuQos->data_lv_length = 0;
		goto End;
	}

	if (MAX_CPU_QOS_LV_SZ != MAX_DATA_QOS_LV_SIZE) {
		pr_notice("cpu qos info data sz mis-match");
		ret = -1;
		goto End;
	}

	memset(&mtkQosData, 0, sizeof(struct mtk_qos_mbrain_data));
	if (qos_mbrain_get_data(&mtkQosData) != 0) {
		pr_info("qos_mbrain_get_data fail\n");
		ret = -1;
		goto End;
	}

	pMemoryCpuQos->version = mtkQosData.version;
	pMemoryCpuQos->data_lv_length = mtkQosData.data_length;

	for (i = 0; i < MAX_CPU_QOS_LV_SZ; i++)
		pMemoryCpuQos->data[i] = mtkQosData.data[i];

End:
	return ret;
}

static int mbraink_v6995_memory_getMMQosInfo
	(struct mbraink_mem_mmQosInfo  *pMemoryMMQos)
{
	int ret = 0;
	int i = 0;
	int level = 0;
	struct MM_SWCount_Data *SWCount = NULL;

	if (pMemoryMMQos == NULL) {
		ret = -1;
		goto End;
	}

	if (mbraink_v6995_pmic_read() != MT6661_RESERVED_VAL) {
		pMemoryMMQos->subsys_num = 0;
		goto End;
	}

	if (MAX_MMQOS_SUBSYS != MAX_SUBSYS_NUMS) {
		pr_notice("mm qos info subsys sz mis-match");
		ret = -1;
		goto End;
	}

	if (MAX_MMQOS_SWCNT_LV_SZ != MAX_SW_CNT_LEVEL_NUM) {
		pr_notice("mm qos info SW cnt sz mis-match");
		ret = -1;
		goto End;
	}

	SWCount = get_mm_sw_cnt_for_mbrain();
	if (SWCount) {
		pMemoryMMQos->version = 1;
		pMemoryMMQos->subsys_num = MAX_SUBSYS_NUMS;
		for (i = 0; i < MAX_SUBSYS_NUMS; i++) {
			pMemoryMMQos->mmQosSub[i].sid = SWCount[i].sid;
			pMemoryMMQos->mmQosSub[i].data_lv_length =
				SWCount[i].data_length;
			for (level = 0; level < MAX_SW_CNT_LEVEL_NUM; level++) {
				pMemoryMMQos->mmQosSub[i].sw_cnt[level] =
					SWCount[i].sw_cnt_level[level].count;
			}
		}
	} else {
		pr_info("get mm sw cnt is NULL\n");
		ret = -1;
		goto End;
	}

End:
	return ret;
}
*/
static int mbraink_v6995_memory_getCmDDRVoteInfo(struct mbraink_memory_cmDDRVoteInfo *pCmDDRVoteInfo)
{
	int i = 0;
	struct cm_ddr_vote_info cmDDRVoteInfo;
	int ret = 0;

	memset(&cmDDRVoteInfo, 0x00, sizeof(struct cm_ddr_vote_info));
	if (pCmDDRVoteInfo == NULL) {
		pr_info("(%s)cm ddr vote is null\n", __func__);
		return -1;
	}

	if (NR_DRAM_OPP > MAX_NR_DRAM_OPP) {
		pr_info("(%s) check cm ddr vote struct fail\n", __func__);
		return -1;
	}

	ret = cm_profile_get_ddr_vote(&cmDDRVoteInfo);
	if (ret != 0) {
		pr_info("(%s) get cm ddr vote fail\n", __func__);
		return ret;
	}

	for (i = 0; i < NR_DRAM_OPP; i++) {
		pCmDDRVoteInfo->ddr_info[i] = cmDDRVoteInfo.ddr_info[i];
		pCmDDRVoteInfo->ceil_info[i] = cmDDRVoteInfo.ceil_info[i];
		pCmDDRVoteInfo->floor_info[i] = cmDDRVoteInfo.floor_info[i];
	}

	return ret;
}

static int mbraink_v6995_memory_getSlbcCacheInfo(
	struct mbraink_memory_slbc_cache_info *pSlbcCacheInfo)
{
	int ret = 0;

	if (pSlbcCacheInfo == NULL) {
		pr_info("%s: slbc_cache_info is null.\n", __func__);
		return -1;
	}

	/* Get cache info based on UID (ID_CPU or ID_GPU) */
	pSlbcCacheInfo->cache_size = slbc_get_cache_size(pSlbcCacheInfo->slbc_uid);
	pSlbcCacheInfo->hit_rate = slbc_get_cache_hit_rate(pSlbcCacheInfo->slbc_uid);
	pSlbcCacheInfo->hit_bw = slbc_get_cache_hit_bw(pSlbcCacheInfo->slbc_uid);

	pr_info("%s: uid=%u, size=%d, hit_rate=%d, hit_bw=%d\n",
		__func__,
		pSlbcCacheInfo->slbc_uid,
		pSlbcCacheInfo->cache_size,
		pSlbcCacheInfo->hit_rate,
		pSlbcCacheInfo->hit_bw);

	return ret;
}

static struct mbraink_memory_ops mbraink_v6995_memory_ops = {
	.getDdrInfo = mbraink_v6995_memory_getDdrInfo,
	.getMdvInfo = mbraink_v6995_memory_getMdvInfo,
	.get_ufs_info = mbraink_v6995_get_ufs_info,
	.getEmiInfo = mbraink_v6995_memory_getEmiInfo,
	.getCmProfileInfo = mbraink_v6995_memory_getCmProfileInfo,
	.getVsmrInfo = mbraink_v6995_memory_getVsmrInfo,
	.getCmVoteInfo = mbraink_v6995_memory_getCmVoteInfo,
	//.getCpuQosInfo = mbraink_v6995_memory_getCPUQosInfo,
	//.getMMQosInfo = mbraink_v6995_memory_getMMQosInfo,
	.getDramHWInfo = mbraink_v6995_memory_getDramHWInfo,
	.getCmDDRVoteInfo = mbraink_v6995_memory_getCmDDRVoteInfo,
	.getDmabufCacheSyncInfo = mbraink_v6995_memory_getDmabufCacheSyncInfo,
	.getSlbcCacheInfo = mbraink_v6995_memory_getSlbcCacheInfo,
};

/*This function must be called in mutex*/
static void mbraink_slbc_data_send(unsigned int cnt)
{
	char netlink_buf[NETLINK_EVENT_MESSAGE_SIZE] = {'\0'};
	int n = 0;
	int pos = 0;
	int idx = 0;

	for (idx = 0; idx < cnt; idx++) {
		if (idx % 16 == 0) {
			pos = 0;
			n = snprintf(netlink_buf,
				NETLINK_EVENT_MESSAGE_SIZE, "%s ",
				NETLINK_EVENT_SYSSLBC);
			if (n < 0 || n >= NETLINK_EVENT_MESSAGE_SIZE)
				break;
			pos += n;
		}
		n = snprintf(netlink_buf + pos, NETLINK_EVENT_MESSAGE_SIZE - pos,
			"%llu:%llu:%llu:%u ",
			slbc_info[idx].start,
			slbc_info[idx].end,
			slbc_info[idx].slbc_gpu_wb,
			slbc_info[idx].count);
		if (n < 0 || n >= NETLINK_EVENT_MESSAGE_SIZE - pos)
			break;
		pos += n;

		if (idx % 16 == 15 || (idx == (cnt - 1) && idx % 16 != 0)) {
			mbraink_netlink_send_msg(netlink_buf);
			memset(netlink_buf, 0, NETLINK_EVENT_MESSAGE_SIZE);
		}
	}
}

static int mbraink_slbc_thread_func(void *data)
{
	long long timestamp = 0;
	struct timespec64 tv = { 0 };
	unsigned long long val = 0;
	unsigned long long last_val = 0;
	unsigned int idx = 0;
	unsigned int count = 0;

	while (!kthread_should_stop()) {
		slbc_get_gpu_wb(&val);

		mutex_lock(&mbraink_slbc_lock);

		if (slbc_info) {
			if (count == 0) {
				ktime_get_real_ts64(&tv);
				timestamp = (tv.tv_sec*1000)+(tv.tv_nsec/1000000);
				slbc_info[idx].start = timestamp;
			}

			if (count < slbc_period_ms) {
				count++;
			} else {
				ktime_get_real_ts64(&tv);
				timestamp = (tv.tv_sec*1000)+(tv.tv_nsec/1000000);
				slbc_info[idx].end = timestamp;
				slbc_info[idx].count = count;
				slbc_info[idx].slbc_gpu_wb = val - last_val;
				idx++;
				last_val = val;
				count = 0;
			}
			if (idx == slbc_upload_cnt) {
				idx = 0;
				mbraink_slbc_data_send(slbc_upload_cnt);
				memset(slbc_info, 0,
					sizeof(struct mbraink_v6995_slbc_info) * slbc_upload_cnt);
			}
		}
		mutex_unlock(&mbraink_slbc_lock);
		usleep_range(530, 550);
	}
	return 0;
}

static ssize_t mbraink_platform_slbc_info_show(struct device *dev,
						struct device_attribute *attr,
						char *buf)
{
	return snprintf(buf, PAGE_SIZE, "slbc_period_ms = %u, slbc_upload_cnt=%u...\n"
			, slbc_period_ms, slbc_upload_cnt);
}

static ssize_t mbraink_platform_slbc_info_store(struct device *dev,
						struct device_attribute *attr,
						const char *buf,
						size_t count)
{
	unsigned int command;
	int retSize = 0;
	unsigned int upload_cnt = 0;

	retSize = sscanf(buf, "%d %u %u", &command, &slbc_period_ms, &upload_cnt);
	if (retSize == -1)
		return 0;
	if (slbc_period_ms < 400)
		slbc_period_ms = 400;
	if (slbc_period_ms > 1000)
		slbc_period_ms = 1000;
	if (upload_cnt < 25)
		upload_cnt = 25;
	if (upload_cnt > 180)
		upload_cnt = 180;

	pr_info("%s: Get Command (%d), slbc_period_ms (%u)\n",
		__func__,
		command,
		slbc_period_ms);

	if (command == 1) {
		mutex_lock(&mbraink_slbc_lock);

		if (!slbc_info) {
			slbc_upload_cnt = upload_cnt;
			pr_info("%s: Get size(%d)\n",
				__func__,
				slbc_upload_cnt);
			slbc_info =
				vmalloc(sizeof(struct mbraink_v6995_slbc_info) * slbc_upload_cnt);
			if (!slbc_info)
				pr_err("%s: slbc_info buffer create failed!\n", __func__);
		} else
			pr_info("slbc_info buffer has already existed!\n");

		mutex_unlock(&mbraink_slbc_lock);

		if (!mbraink_slbc_thread) {
			mbraink_slbc_thread =
				kthread_run(mbraink_slbc_thread_func,
					NULL,
					"mbraink_v6995_slbc_thread");
			if (!mbraink_slbc_thread)
				pr_info("%s: mbraink_v6995_slbc_thread create fail!\n",
					__func__);
		} else
			pr_info("mbraink_v6995_slbc_thread has already existed!\n");
	} else {
		if (mbraink_slbc_thread) {
			kthread_stop(mbraink_slbc_thread);
			mbraink_slbc_thread = NULL;
		} else
			pr_notice("mbraink_v6995_slbc_thread does not exist!\n");

		mutex_lock(&mbraink_slbc_lock);

		if (slbc_info) {
			vfree(slbc_info);
			slbc_info = NULL;
		} else
			pr_notice("slbc_info buffer does not exist!\n");

		mutex_unlock(&mbraink_slbc_lock);
	}

	return count;
}
static DEVICE_ATTR_RW(mbraink_platform_slbc_info);

int mbraink_v6995_memory_init(struct device *dev)
{
	int ret = 0;
#if IS_ENABLED(CONFIG_DEVICE_MODULES_SCSI_UFS_MEDIATEK)
	struct device_node *phy_node = NULL;
	struct platform_device *phy_pdev = NULL;
#endif

	if (dev) {
		ret = device_create_file(dev, &dev_attr_mbraink_platform_slbc_info);
		ret = device_create_file(dev, &dev_attr_mbraink_platform_dmabuf_info);
	}

	ret = register_mbraink_memory_ops(&mbraink_v6995_memory_ops);

	if (dev) {
		mbraink_v6995_device = dev;

#if IS_ENABLED(CONFIG_DEVICE_MODULES_SCSI_UFS_MEDIATEK)
		phy_node = of_parse_phandle(dev->of_node, "ufsnotify", 0);
		if (phy_node) {
			phy_pdev = of_find_device_by_node(phy_node);
			if (phy_pdev)
				ufs_mb_register(phy_pdev, ufs2mbrain_event_notify);
		}
#endif

		memset(mbraink_dmabuf_tracelist_data, 0,
				sizeof(struct mbraink_dmabuf_cache_sync_info)
					* MAX_DMABUF_TRACE_NUM);
		dmabuf_idx = 0;
		dmabuf_slot = 0;
		dmabuf_r_timestamp = 0;
		mb_dmabuf_thread_stop = false;
		dmabuf_cachesync_enable = true;

		ret = register_dmabuf_mbrain_cb(mbraink_memory_dmabuf_cb);
		if (ret != 0) {
			pr_info("register dmabuf callback failed by: %d", ret);
			return ret;
		}

		mb_dmabuf_evt_thread = kthread_run(dmabuf_evt_thread_func,
								NULL,
								"mb_dmabuf_evt_thread");

		if (IS_ERR(mb_dmabuf_evt_thread)) {
			pr_info("[MBK] Failed to create thread\n");
			return PTR_ERR(mb_dmabuf_evt_thread);
		}

	} else
		pr_notice("memory init dev is NULL");

	return ret;
}

int mbraink_v6995_memory_deinit(struct device *dev)
{
	int ret = 0;
#if IS_ENABLED(CONFIG_DEVICE_MODULES_SCSI_UFS_MEDIATEK)
	struct device_node *phy_node = NULL;
	struct platform_device *phy_pdev = NULL;
#endif

	if (dev) {
		device_remove_file(dev, &dev_attr_mbraink_platform_slbc_info);
		device_remove_file(dev, &dev_attr_mbraink_platform_dmabuf_info);
	}
	ret = unregister_mbraink_memory_ops();

#if IS_ENABLED(CONFIG_DEVICE_MODULES_SCSI_UFS_MEDIATEK)
	if (dev) {
		phy_node = of_parse_phandle(dev->of_node, "ufsnotify", 0);
		if (phy_node) {
			phy_pdev = of_find_device_by_node(phy_node);
			if (phy_pdev)
				ufs_mb_unregister(phy_pdev);
		}
	}
#endif

	unregister_dmabuf_mbrain_cb();
	if (mb_dmabuf_evt_thread) {
		mb_dmabuf_thread_stop = true;
		wake_up_interruptible(&dmabuf_event_wait);
		kthread_stop(mb_dmabuf_evt_thread);
	}

	struct dmabuf_event_item *eventItem, *tmp;
	unsigned long flags;

	spin_lock_irqsave(&dmabuf_queue_lock, flags);
	list_for_each_entry_safe(eventItem, tmp, &dmabuf_event_queue, list) {
		list_del(&eventItem->list);
		kfree(eventItem);
	}
	spin_unlock_irqrestore(&dmabuf_queue_lock, flags);

	mbraink_v6995_device = NULL;

	return ret;
}

