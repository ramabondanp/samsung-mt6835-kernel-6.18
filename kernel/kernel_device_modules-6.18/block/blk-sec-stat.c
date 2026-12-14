// SPDX-License-Identifier: GPL-2.0
/*
 *  Samsung Block Statistics
 *
 *  Copyright (C) 2021 Manjong Lee <mj0123.lee@samsung.com>
 *  Copyright (C) 2021 Junho Kim <junho89.kim@samsung.com>
 *  Copyright (C) 2021 Changheun Lee <nanich.lee@samsung.com>
 *  Copyright (C) 2021 Seunghwan Hyun <seunghwan.hyun@samsung.com>
 *  Copyright (C) 2021 Tran Xuan Nam <nam.tx2@samsung.com>
 */

#include <linux/sysfs.h>
#include <linux/module.h>
#include <linux/blk_types.h>
#include <linux/blkdev.h>
#include <linux/blk-mq.h>
#include <linux/part_stat.h>
#include <linux/mutex.h>
#include <linux/timer.h>

#include "blk-sec.h"

struct accumulated_stat {
	struct timespec64 uptime;
	unsigned long sectors[3];       /* READ, WRITE, DISCARD */
	unsigned long ios[3];
	unsigned long iot;
	unsigned long hcgc_count;
	unsigned long hcgc_amount;
	unsigned long hcgc_working_time;
};

static struct accumulated_stat old, new;

struct clk_scale {
	unsigned int enable;
	unsigned int ref_cnt;
	struct mutex lock;
	struct timer_list timeout_timer;
	struct work_struct timeout_work;
};

static struct clk_scale clk_scale = {
	.enable = 1,
	.ref_cnt = 0,
};

#define CLKSCALE_TIMEOUT_MS (30 * 60 * MSEC_PER_SEC) /* 30 minutes */

extern int blk_sec_stat_pio_init(struct kobject *kobj);
extern void blk_sec_stat_pio_exit(struct kobject *kobj);
extern struct pio_node *get_pio_node(struct request *rq);
extern void update_pio_node(struct request *rq,
		unsigned int data_size, struct pio_node *pio);
extern void put_pio_node(struct pio_node *pio);

extern int blk_sec_stat_traffic_init(struct kobject *kobj);
extern void blk_sec_stat_traffic_exit(struct kobject *kobj);
extern void blk_sec_stat_traffic_prepare(struct request *rq);
extern void blk_sec_stat_traffic_update(struct request *rq,
		unsigned int data_size);

void blk_sec_stat_account_init(struct request_queue *q)
{
	if (!blk_sec_internal_disk())
		pr_err("%s: Can't find internal disk info!", __func__);
}
EXPORT_SYMBOL(blk_sec_stat_account_init);

void blk_sec_stat_account_exit(struct elevator_queue *eq)
{
}
EXPORT_SYMBOL(blk_sec_stat_account_exit);

#define UNSIGNED_DIFF(n, o) (((n) >= (o)) ? ((n) - (o)) : ((n) + (0 - (o))))
#define SECTORS2KB(x) ((x) / 2)

static inline void get_monotonic_boottime(struct timespec64 *ts)
{
	*ts = ktime_to_timespec64(ktime_get_boottime());
}

static ssize_t diskios_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	struct gendisk *gd = blk_sec_internal_disk();
	struct block_device *bdev;
	long hours;
	int ret;

	if (unlikely(!gd))
		return -EINVAL;

	bdev = gd->part0;

	new.ios[STAT_READ] = part_stat_read(bdev, ios[STAT_READ]);
	new.ios[STAT_WRITE] = part_stat_read(bdev, ios[STAT_WRITE]);
	new.ios[STAT_DISCARD] = part_stat_read(bdev, ios[STAT_DISCARD]);
	new.sectors[STAT_READ] = part_stat_read(bdev, sectors[STAT_READ]);
	new.sectors[STAT_WRITE] = part_stat_read(bdev, sectors[STAT_WRITE]);
	new.sectors[STAT_DISCARD] = part_stat_read(bdev, sectors[STAT_DISCARD]);
	new.iot = jiffies_to_msecs(part_stat_read(bdev, io_ticks)) / 1000;

	get_monotonic_boottime(&(new.uptime));
	hours = (new.uptime.tv_sec - old.uptime.tv_sec) / 60;
	hours = (hours + 30) / 60;

	ret = sprintf(buf, "\"ReadC\":\"%lu\",\"ReadKB\":\"%lu\","
			"\"WriteC\":\"%lu\",\"WriteKB\":\"%lu\","
			"\"DiscardC\":\"%lu\",\"DiscardKB\":\"%lu\","
			"\"IOT\":\"%lu\","
			"\"Hours\":\"%ld\"\n",
			UNSIGNED_DIFF(new.ios[STAT_READ], old.ios[STAT_READ]),
			SECTORS2KB(UNSIGNED_DIFF(new.sectors[STAT_READ], old.sectors[STAT_READ])),
			UNSIGNED_DIFF(new.ios[STAT_WRITE], old.ios[STAT_WRITE]),
			SECTORS2KB(UNSIGNED_DIFF(new.sectors[STAT_WRITE], old.sectors[STAT_WRITE])),
			UNSIGNED_DIFF(new.ios[STAT_DISCARD], old.ios[STAT_DISCARD]),
			SECTORS2KB(UNSIGNED_DIFF(new.sectors[STAT_DISCARD], old.sectors[STAT_DISCARD])),
			UNSIGNED_DIFF(new.iot, old.iot),
			hours);

	old.ios[STAT_READ] = new.ios[STAT_READ];
	old.ios[STAT_WRITE] = new.ios[STAT_WRITE];
	old.ios[STAT_DISCARD] = new.ios[STAT_DISCARD];
	old.sectors[STAT_READ] = new.sectors[STAT_READ];
	old.sectors[STAT_WRITE] = new.sectors[STAT_WRITE];
	old.sectors[STAT_DISCARD] = new.sectors[STAT_DISCARD];
	old.uptime = new.uptime;
	old.iot = new.iot;

	return ret;
}

static ssize_t hcgchist_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	int ret;

	ret = sprintf(buf, "\"HCGC_CNT\":\"%lu\",\"HCGC_100MB\":\"%lu\",\"HCGC_SEC\":\"%lu\"\n",
			UNSIGNED_DIFF(new.hcgc_count, old.hcgc_count),
			UNSIGNED_DIFF(new.hcgc_amount, old.hcgc_amount),
			UNSIGNED_DIFF(new.hcgc_working_time, old.hcgc_working_time));

	old.hcgc_count = new.hcgc_count;
	old.hcgc_amount = new.hcgc_amount;
	old.hcgc_working_time = new.hcgc_working_time;

	return ret;
}

static ssize_t hcgchist_store(struct kobject *kobj, struct kobj_attribute *attr, const char *buf, size_t count)
{
	unsigned long cnt;
	unsigned long amount;
	unsigned long time;

	if (sscanf(buf, "%lu %lu %lu", &cnt, &amount, &time) != 3)
		return count;

	new.hcgc_count = cnt;
	new.hcgc_amount = amount;
	new.hcgc_working_time = time;

	return count;
}
static void clkscale_enable_send_uevent(unsigned int enable)
{
	char clkscale_str[32];
	char *envp[] = { "NAME=BLK_SEC_CS", clkscale_str, NULL, };

	snprintf(clkscale_str, 
		sizeof(clkscale_str), "CLK_SCALE=%u", enable);
	kobject_uevent_env(&blk_sec_dev->kobj, KOBJ_CHANGE, envp);
}

static void clkscale_timeout_work_handler(struct work_struct *work)
{
	bool send_uevent = false;
	unsigned int enable = 0;

	mutex_lock(&clk_scale.lock);

	if (clk_scale.ref_cnt > 0) {
		pr_info("%s: timeout, reset clk_scale.ref_cnt and send enable uevent\n", __func__);
		clk_scale.ref_cnt = 0;
		clk_scale.enable = 1;
		enable = clk_scale.enable;
		send_uevent = true;
	}

	mutex_unlock(&clk_scale.lock);

	/* Use 'enable' instead of 'clk_scale.enable'
	 * to avoid race condition after mutex_unlock */
	if (send_uevent)
		clkscale_enable_send_uevent(enable);
}

static void clkscale_timeout_handler(struct timer_list *timer)
{
	schedule_work(&clk_scale.timeout_work);
}

static ssize_t clkscale_enable_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	unsigned int enable;

	mutex_lock(&clk_scale.lock);
	enable = clk_scale.enable;
	mutex_unlock(&clk_scale.lock);

	return scnprintf(buf, PAGE_SIZE, "%u\n", enable);
}

static ssize_t clkscale_enable_store(struct kobject *kobj, struct kobj_attribute *attr,
	const char *buf, size_t count)
{
	unsigned int enable;
	bool send_uevent = false;
	bool del_timer = false;

	if (kstrtouint(buf, 10, &enable)) {
		pr_err("%s: invalid input format\n", __func__);
		return -EINVAL;
	}

	if (enable != 0 && enable != 1) {
		pr_err("%s: invalid value %u (must be 0 or 1)\n", __func__, enable);
		return -EINVAL;
	}

	mutex_lock(&clk_scale.lock);

	clk_scale.enable = enable;

	if (!clk_scale.enable) {
		/* ref_cnt 0 -> 1 */
		if (++clk_scale.ref_cnt == 1)
			send_uevent = true;

		mod_timer(&clk_scale.timeout_timer,
			jiffies + msecs_to_jiffies(CLKSCALE_TIMEOUT_MS));
	} else {
		if (clk_scale.ref_cnt == 0) {
			mutex_unlock(&clk_scale.lock);
			return count;
		}

		/* ref_cnt 1 -> 0 */
		if (--clk_scale.ref_cnt == 0) {
			send_uevent = true;
			del_timer = true;
		}
	}

	pr_info("%s: en:%u ref:%u\n", __func__, clk_scale.enable, clk_scale.ref_cnt);

	mutex_unlock(&clk_scale.lock);

	if (del_timer)
		timer_delete_sync(&clk_scale.timeout_timer);

	/* Use 'enable' instead of 'clk_scale.enable'
	* to avoid race condition after mutex_unlock */
	if (send_uevent)
		clkscale_enable_send_uevent(enable);

	return count;
}

static ssize_t clkscale_ref_cnt_show(struct kobject *kobj, struct kobj_attribute *attr, char *buf)
{
	unsigned int ref_cnt;

	mutex_lock(&clk_scale.lock);
	ref_cnt = clk_scale.ref_cnt;
	mutex_unlock(&clk_scale.lock);

	return scnprintf(buf, PAGE_SIZE, "%u\n", ref_cnt);
}

static inline bool may_account_rq(struct request *rq)
{
	struct gendisk *gd = blk_sec_internal_disk();

	if (unlikely(!gd))
		return false;

	if (gd->queue != rq->q)
		return false;

	return true;
}

void blk_sec_stat_account_io_prepare(struct request *rq, void *ptr_pio)
{
	if (unlikely(!may_account_rq(rq)))
		return;

	blk_sec_stat_traffic_prepare(rq);
	*(struct pio_node **)ptr_pio = get_pio_node(rq);
}
EXPORT_SYMBOL(blk_sec_stat_account_io_prepare);

void blk_sec_stat_account_io_complete(struct request *rq,
		unsigned int data_size, void *pio)
{
	if (unlikely(!may_account_rq(rq)))
		return;

	blk_sec_stat_traffic_update(rq, data_size);
	update_pio_node(rq, data_size, (struct pio_node *)pio);
}
EXPORT_SYMBOL(blk_sec_stat_account_io_complete);

void blk_sec_stat_account_io_finish(struct request *rq, void *ptr_pio)
{
	if (unlikely(!may_account_rq(rq)))
		return;

	put_pio_node(*(struct pio_node **)ptr_pio);
	*(struct pio_node **)ptr_pio = NULL;
}
EXPORT_SYMBOL(blk_sec_stat_account_io_finish);

static struct kobj_attribute diskios_attr = __ATTR(diskios, 0444, diskios_show,  NULL);
static struct kobj_attribute hcgchist_attr = __ATTR(hcgchist, 0644, hcgchist_show, hcgchist_store);
static struct kobj_attribute clkscale_enable_attr = __ATTR(clkscale_enable, 0644, clkscale_enable_show, clkscale_enable_store);
static struct kobj_attribute clkscale_ref_cnt_attr = __ATTR_RO(clkscale_ref_cnt);

static const struct attribute *blk_sec_stat_attrs[] = {
	&diskios_attr.attr,
	&hcgchist_attr.attr,
	&clkscale_enable_attr.attr,
	&clkscale_ref_cnt_attr.attr,
	NULL,
};

static struct kobject *blk_sec_stats_kobj;

static int __init blk_sec_stats_init(void)
{
	int retval;

	blk_sec_stats_kobj = kobject_create_and_add("blk_sec_stats", kernel_kobj);
	if (!blk_sec_stats_kobj)
		return -ENOMEM;

	retval = sysfs_create_files(blk_sec_stats_kobj, blk_sec_stat_attrs);
	if (retval) {
		kobject_put(blk_sec_stats_kobj);
		return retval;
	}

	retval = blk_sec_stat_pio_init(blk_sec_stats_kobj);
	if (retval)
		pr_err("%s: fail to initialize PIO sub module", __func__);

	retval = blk_sec_stat_traffic_init(blk_sec_stats_kobj);
	if (retval)
		pr_err("%s: fail to initialize TRAFFIC sub module", __func__);

	mutex_init(&clk_scale.lock);
	INIT_WORK(&clk_scale.timeout_work, clkscale_timeout_work_handler);
	timer_setup(&clk_scale.timeout_timer, clkscale_timeout_handler, 0);

	return 0;
}

static void __exit blk_sec_stats_exit(void)
{
	timer_delete_sync(&clk_scale.timeout_timer);
	cancel_work_sync(&clk_scale.timeout_work);
	blk_sec_stat_traffic_exit(blk_sec_stats_kobj);
	blk_sec_stat_pio_exit(blk_sec_stats_kobj);
	sysfs_remove_files(blk_sec_stats_kobj, blk_sec_stat_attrs);
	kobject_put(blk_sec_stats_kobj);
}

module_init(blk_sec_stats_init);
module_exit(blk_sec_stats_exit);
MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Manjong Lee <mj0123.lee@samsung.com>");
MODULE_DESCRIPTION("Samsung block layer statistics module for various purposes");
MODULE_VERSION("1.0");
