// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"

#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/bio.h>
#include <linux/bitops.h>
#include <linux/freezer.h>
#include <linux/psi.h>
#include <linux/kfifo.h>
#include <linux/swap.h>
#include <linux/delay.h>
#include <linux/kcompressd.h>

static bool enable_kcompressd;
static bool kcompressd_in_change = true;
static unsigned int nr_kcompressd;
static unsigned int kfifo_size_per_kcompressd;
static struct kcompress *kcompress;
static DEFINE_RWLOCK(kcompressd_rwlock);

struct kcompressd_para {
	wait_queue_head_t *kcompressd_wait;
	struct kfifo *write_fifo;
	atomic_t *running;
};

static struct kcompressd_para *kcompressd_para;

struct write_work {
	void *mem;
	struct bio *bio;
	compress_callback cb;
};

static int kcompressd(void *para)
{
	struct task_struct *tsk = current;
	struct kcompressd_para *p = (struct kcompressd_para *)para;
	unsigned long pflags;

	tsk->flags |= PF_MEMALLOC | PF_KSWAPD;
	set_freezable();

	while (!kthread_should_stop()) {
		atomic_set(p->running, 0);
		wait_event_freezable(*p->kcompressd_wait, !kfifo_is_empty(p->write_fifo));
		atomic_set(p->running, 1);

		psi_memstall_enter(&pflags);
		while (!kfifo_is_empty(p->write_fifo)) {
			struct write_work entry;

			if (sizeof(struct write_work) == kfifo_out(p->write_fifo,
						&entry, sizeof(struct write_work))) {
				entry.cb(entry.mem, entry.bio);
				bio_put(entry.bio);
			}
		}
		psi_memstall_leave(&pflags);
	}

	tsk->flags &= ~(PF_MEMALLOC | PF_KSWAPD);
	return 0;
}

static int init_write_fifos(void)
{
	int i;

	for (i = 0; i < nr_kcompressd; i++) {
		if (kfifo_alloc(&kcompress[i].write_fifo,
					kfifo_size_per_kcompressd * sizeof(struct write_work), GFP_KERNEL)) {
			pr_info("Failed to alloc kfifo %d\n", i);
			/* Cleanup already allocated fifos */
			while (--i >= 0)
				kfifo_free(&kcompress[i].write_fifo);
			return -ENOMEM;
		}
	}
	return 0;
}

static void cleanup_kfifos(int idx)
{
	struct write_work entry;

	while (sizeof(struct write_work) == kfifo_out(&kcompress[idx].write_fifo,
				&entry, sizeof(struct write_work))) {
		entry.cb(entry.mem, entry.bio);
		bio_put(entry.bio);
	}
	kfifo_free(&kcompress[idx].write_fifo);
}

static int kcompress_update(void)
{
	int i;
	int ret;

	kcompress = kvmalloc_array(nr_kcompressd, sizeof(struct kcompress), GFP_KERNEL);
	if (!kcompress)
		return -ENOMEM;

	kcompressd_para = kvmalloc_array(nr_kcompressd, sizeof(struct kcompressd_para), GFP_KERNEL);
	if (!kcompressd_para) {
		ret = -ENOMEM;
		goto release_kcompress;
	}

	ret = init_write_fifos();
	if (ret) {
		pr_info("Init write fifos failed!\n");
		goto release_kcompress_para;
	}

	for (i = 0; i < nr_kcompressd; i++) {
		init_waitqueue_head(&kcompress[i].kcompressd_wait);
		kcompressd_para[i].kcompressd_wait = &kcompress[i].kcompressd_wait;
		kcompressd_para[i].write_fifo = &kcompress[i].write_fifo;
		kcompressd_para[i].running = &kcompress[i].running;
	}

	/* Successful */
	return 0;

release_kcompress_para:
	kvfree(kcompressd_para);

release_kcompress:
	kvfree(kcompress);

	return ret;
}

static void stop_all_kcompressd_thread(void)
{
	int i;

	for (i = 0; i < nr_kcompressd; i++) {
		if (kcompress[i].kcompressd) {
			kthread_stop(kcompress[i].kcompressd);
			kcompress[i].kcompressd = NULL;
			cleanup_kfifos(i);
		}
	}
}

#define MAX_NR_KCOMPRESSD	(4)
static int do_nr_kcompressd_handler(const char *val,
		const struct kernel_param *kp)
{
	int ret;
	int i;
	unsigned int old_nr_kcompressd = nr_kcompressd;
	unsigned int new_nr_kcompressd;

	/* Parse the new value first */
	ret = kstrtouint(val, 10, &new_nr_kcompressd);
	if (ret) {
		pr_info("Invalid number of kcompressd.\n");
		return -EINVAL;
	}

	if (new_nr_kcompressd == 0 || new_nr_kcompressd > MAX_NR_KCOMPRESSD)
		return -EINVAL;

	if (new_nr_kcompressd == old_nr_kcompressd)
		return 0;  /* No change needed */

	/* Disable with write lock */
	write_lock(&kcompressd_rwlock);

	/* someone is updating kcompressd */
	if (kcompressd_in_change) {
		write_unlock(&kcompressd_rwlock);
		return -EBUSY;
	}

	enable_kcompressd = false;
	kcompressd_in_change = true;
	write_unlock(&kcompressd_rwlock);

	/* Stop all old threads (uses old nr_kcompressd) */
	stop_all_kcompressd_thread();

	/* Free old arrays */
	kvfree(kcompress);
	kvfree(kcompressd_para);
	kcompress = NULL;
	kcompressd_para = NULL;

	/* Update the parameter */
	nr_kcompressd = new_nr_kcompressd;

	/* Allocate new arrays with new size */
	ret = kcompress_update();
	if (ret) {
		pr_info("Failed to update kcompress with new size\n");
		nr_kcompressd = 0;  /* Mark as disabled */
		ret = -ENOMEM;
		goto exit;
	}

	/* Start new threads */
	for (i = 0; i < nr_kcompressd; i++) {
		kcompress[i].kcompressd = kthread_run(kcompressd,
						      &kcompressd_para[i],
						      "kcompressd:%d", i);
		if (IS_ERR(kcompress[i].kcompressd)) {
			pr_info("Failed to start kcompressd:%d, errno=%ld\n",
					i, PTR_ERR(kcompress[i].kcompressd));

			/* Clean up any threads we started */
			while (--i >= 0) {
				kthread_stop(kcompress[i].kcompressd);
				cleanup_kfifos(i);
			}

			kvfree(kcompress);
			kvfree(kcompressd_para);
			kcompress = NULL;
			kcompressd_para = NULL;
			nr_kcompressd = 0;
			ret = -ENOMEM;
			goto exit;
		}
	}

exit:
	/* Re-enable with write lock */
	write_lock(&kcompressd_rwlock);
	kcompressd_in_change = false;

	/* Enable kcompressd if update successfully */
	if (!ret)
		enable_kcompressd = true;

	write_unlock(&kcompressd_rwlock);

	if (!ret)
		pr_info("kcompressd count changed from %u to %u\n",
			old_nr_kcompressd, new_nr_kcompressd);

	return ret;
}

static const struct kernel_param_ops param_ops_change_nr_kcompressd = {
	.set = &do_nr_kcompressd_handler,
	.get = &param_get_uint,
	.free = NULL,
};

module_param_cb(nr_kcompressd, &param_ops_change_nr_kcompressd,
		&nr_kcompressd, 0644);
MODULE_PARM_DESC(nr_kcompressd, "Number of pre-created daemon for page compression");

#define MAX_KFIFO_SIZE	(INIT_KFIFO_SIZE)
#define MIN_KFIFO_SIZE	(INIT_KFIFO_SIZE >> 3)
static int do_kfifo_size_per_kcompressd_handler(const char *val,
		const struct kernel_param *kp)
{
	int ret;
	int i;
	unsigned int new_size;

	/* Parse the new value first */
	ret = kstrtouint(val, 10, &new_size);
	if (ret) {
		pr_info("Invalid size of kfifo for kcompressd.\n");
		return -EINVAL;
	}

	if (new_size < MIN_KFIFO_SIZE || new_size > MAX_KFIFO_SIZE)
		return -EINVAL;

	if (new_size == kfifo_size_per_kcompressd)
		return 0;  /* No change needed */

	/* Disable with write lock */
	write_lock(&kcompressd_rwlock);

	/* Someone is updating kcompressd */
	if (kcompressd_in_change) {
		write_unlock(&kcompressd_rwlock);
		return -EBUSY;
	}

	enable_kcompressd = false;
	kcompressd_in_change = true;
	write_unlock(&kcompressd_rwlock);

	/* Stop all threads */
	stop_all_kcompressd_thread();

	/* Update parameter */
	kfifo_size_per_kcompressd = new_size;

	/* Reinitialize fifos with new size */
	ret = init_write_fifos();
	if (ret) {
		pr_info("Init write fifos failed!\n");
		ret = -ENOMEM;
		goto exit;
	}

	/* Restart threads */
	for (i = 0; i < nr_kcompressd; i++) {
		kcompress[i].kcompressd = kthread_run(kcompressd,
						      &kcompressd_para[i],
						      "kcompressd:%d", i);
		if (IS_ERR(kcompress[i].kcompressd)) {
			pr_info("Failed to start kcompressd:%d, errno=%ld\n",
					i, PTR_ERR(kcompress[i].kcompressd));

			/* Clean up any threads we started */
			while (--i >= 0) {
				kthread_stop(kcompress[i].kcompressd);
				cleanup_kfifos(i);
			}

			ret = -ENOMEM;
			goto exit;
		}
	}

exit:
	/* Re-enable with write lock */
	write_lock(&kcompressd_rwlock);
	kcompressd_in_change = false;

	/* Enable kcompressd if update successfully */
	if (!ret)
		enable_kcompressd = true;
	write_unlock(&kcompressd_rwlock);

	if (!ret)
		pr_info("kfifo size changed to %u\n", kfifo_size_per_kcompressd);

	return ret;
}

static const struct kernel_param_ops param_ops_change_kfifo_size_per_kcompressd = {
	.set = &do_kfifo_size_per_kcompressd_handler,
	.get = &param_get_uint,
	.free = NULL,
};

module_param_cb(kfifo_size_per_kcompressd, &param_ops_change_kfifo_size_per_kcompressd,
		&kfifo_size_per_kcompressd, 0644);
MODULE_PARM_DESC(kfifo_size_per_kcompressd,
		"Size of kfifo for kcompressd");

int schedule_bio_write(void *mem, struct bio *bio, compress_callback cb)
{
	int i;
	bool submit_success = false;

	struct write_work entry = {
		.mem = mem,
		.bio = bio,
		.cb = cb
	};

	if (!current_is_kswapd())
		return -EBUSY;

	read_lock(&kcompressd_rwlock);

	if (unlikely(!enable_kcompressd)) {
		read_unlock(&kcompressd_rwlock);
		return -EBUSY;
	}

	if (!nr_kcompressd) {
		read_unlock(&kcompressd_rwlock);
		return -EBUSY;
	}

	bio_get(bio);

	for (i = 0; i < nr_kcompressd; i++) {
		submit_success =
			(kfifo_avail(&kcompress[i].write_fifo) >= sizeof(struct write_work)) &&
			(sizeof(struct write_work) == kfifo_in(&kcompress[i].write_fifo,
					 &entry, sizeof(struct write_work)));

		if (submit_success) {
			if (!atomic_read(&kcompress[i].running))
				wake_up(&kcompress[i].kcompressd_wait);
			read_unlock(&kcompressd_rwlock);
			return 0;
		}
	}

	bio_put(bio);
	read_unlock(&kcompressd_rwlock);
	return -EBUSY;
}
EXPORT_SYMBOL(schedule_bio_write);

static int __init kcompressd_init(void)
{
	int i;
	int ret;

	nr_kcompressd = DEFAULT_NR_KCOMPRESSD;
	kfifo_size_per_kcompressd = INIT_KFIFO_SIZE;

	ret = kcompress_update();
	if (ret) {
		pr_info("Init kcompressd failed!\n");
		return ret;
	}

	for (i = 0; i < nr_kcompressd; i++) {
		kcompress[i].kcompressd = kthread_run(kcompressd, &kcompressd_para[i], "kcompressd:%d", i);
		if (IS_ERR(kcompress[i].kcompressd)) {
			pr_info("Failed to start kcompressd:%d in %s, errno=%ld\n", i, __func__,
					PTR_ERR(kcompress[i].kcompressd));

			/* Clean up all threads we've already started */
			while (--i >= 0) {
				kthread_stop(kcompress[i].kcompressd);
				cleanup_kfifos(i);
			}

			/* Free allocated memory */
			kvfree(kcompress);
			kvfree(kcompressd_para);

			return -ENOMEM;
		}
	}

	write_lock(&kcompressd_rwlock);
	kcompressd_in_change = false;
	enable_kcompressd = true;
	write_unlock(&kcompressd_rwlock);
	return 0;
}

static void __exit kcompressd_exit(void)
{
	/* Disable with write lock */
	write_lock(&kcompressd_rwlock);

	/* Someone is updating kcompressd */
	if (kcompressd_in_change) {
		write_unlock(&kcompressd_rwlock);
		return;
	}

	enable_kcompressd = false;
	kcompressd_in_change = true;
	write_unlock(&kcompressd_rwlock);

	stop_all_kcompressd_thread();

	kvfree(kcompress);
	kvfree(kcompressd_para);
}

module_init(kcompressd_init);
module_exit(kcompressd_exit);

MODULE_LICENSE("Dual BSD/GPL");
MODULE_AUTHOR("Qun-Wei Lin <qun-wei.lin@mediatek.com>");
MODULE_DESCRIPTION("Separate the page compression from the memory reclaiming");

#pragma GCC diagnostic pop

