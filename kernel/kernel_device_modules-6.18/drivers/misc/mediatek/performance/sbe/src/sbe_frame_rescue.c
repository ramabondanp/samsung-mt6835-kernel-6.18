// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/workqueue.h>
#include <linux/slab.h>
#include <linux/hrtimer.h>
#include <linux/ktime.h>
#include <linux/kthread.h>
#include <linux/sched/clock.h>
#include <uapi/linux/sched/types.h>
#include <linux/sched/cputime.h>
#include <linux/sched/task.h>
#include <linux/mutex.h>

#include "sbe_base.h"
#include "sbe_cpu_ctrl.h"
#include "sbe_frame_rescue.h"
#include "sbe_usedext.h"
#include "sbe_trace_event.h"

/* Conditional trace macro - only prints when frame_rescue_debug is enabled */
#define frame_rescue_trace(fmt, ...) \
	do { \
		if (frame_rescue_debug) \
			sbe_trace(fmt, ##__VA_ARGS__); \
	} while (0)

static struct kmem_cache *sbe_frame_boost_cachep __ro_after_init;
static int frame_rescue_alloc_fail;

/* forward declarations for rescue-timeout and vsync handlers (file-local) */
static enum hrtimer_restart sbe_frame_rescue_timeout_callback(struct hrtimer *timer);
static enum hrtimer_restart sbe_frame_rescue_timer_half_callback(struct hrtimer *timer);
static enum hrtimer_restart sbe_frame_rescue_timer_one_callback(struct hrtimer *timer);
static enum hrtimer_restart sbe_frame_rescue_buffer_filter_callback(struct hrtimer *timer);
static void sbe_do_rescue_timeout_work(struct sbe_frame_boost *frame_boost);
static void sbe_do_frame_rescue_half(struct sbe_frame_boost *frame_boost);
static void sbe_do_frame_rescue_one(struct sbe_frame_boost *frame_boost);
static void sbe_do_frame_rescue_buffer_filter(struct sbe_frame_boost *frame_boost);

/* Module parameters for tuning */
static int frame_rescue_enable;
module_param(frame_rescue_enable, int, 0644);

static int frame_rescue_debug;
module_param(frame_rescue_debug, int, 0644);

static int frame_rescue_mode;
module_param(frame_rescue_mode, int, 0644);

/* Timer offset parameters (in percentage, 0-100) */
static int rescue_half_p;  /* Default: 50% of frame_interval */
module_param(rescue_half_p, int, 0644);
static int rescue_one_p;  /* Default: 100% of frame_interval */
module_param(rescue_one_p, int, 0644);
static int rescue_timeout;  /* Default: 100% of frame_interval */
module_param(rescue_timeout, int, 0644);
static int rescue_one_offset;  /* Default: 0 */

static int buffer_filter_threshold;  /* Default: 3 for 120hz*/
module_param(buffer_filter_threshold, int, 0644);
static int buffer_filter_delay;  /* Default: 1 for 120hz*/
module_param(buffer_filter_delay, int, 0644);

/* Dynamic checkpoint adjustment parameters */
static int dynamic_checkpoint_enable = 1;  /* Enable dynamic checkpoint adjustment */
module_param(dynamic_checkpoint_enable, int, 0644);
static int heavy_frame_threshold_percent = 80;  /* Threshold:frame_start to traversal > 80%vsync*/
module_param(heavy_frame_threshold_percent, int, 0644);
static int heavy_frame_ratio_threshold = 100;  /* All half rescues must be heavy frames (100%) */
module_param(heavy_frame_ratio_threshold, int, 0644);
static int checkpoint_adjustment_percent = 15;  /* Move half_check forward by 15% */
module_param(checkpoint_adjustment_percent, int, 0644);
static int min_scroll_count_for_adjustment = 6;  /* Start adjustment from 6th scroll */
module_param(min_scroll_count_for_adjustment, int, 0644);

static int is_second_rescue_enable;
static int is_traversal_dynamic_enable;
static int is_traversal_heavy_enable;
static int is_continue_rescue_enable;
static int is_buffer_filter_enable;
static int is_running_rescue_enable;
static int is_margin_enable;

#define DISABLE_BUFFER_FILTER_MIN_COUNT 6
#define BUFFER_FILTER_DROP_120FPS_THRESHOLD 16333333 /* FPS + 1ms*/
#define BUFFER_FILTER_DROP_144FPS_THRESHOLD 14000000 /* FPS + 1ms*/

/* Global array to record rescue_type for different PIDs
 * Array size is 5, using round-robin when PID not found
 * Format: high 14 bits = PID % 16384, low 18 bits = rescue_type
 *
 * Lock-free design rationale:
 * - Each array element is int32, which is atomically read/written on all platforms
 * - We use READ_ONCE/WRITE_ONCE to prevent compiler optimizations and ensure
 *   single-copy atomicity (no torn reads/writes)
 * - The round-robin index uses atomic_t for safe concurrent increment
 * - Slight inconsistency (reading stale data) is acceptable for this use case
 *   since rescue_type is advisory information, not critical for correctness
 */
#define RESCUE_TYPE_RECORD_SIZE 5

/* Frame boost pool - global pool for timer/work management */
static struct sbe_timer_pool_item frame_boost_pool[FRAME_BOOST_POOL_SIZE];
static DEFINE_SPINLOCK(frame_boost_pool_lock);

#define PID_MASK 0xFFFC0000
#define PID_SHIFT 18
#define RESCUE_TYPE_MASK 0x0003FFFF
static int rescue_type_records[RESCUE_TYPE_RECORD_SIZE];
static atomic_t rescue_type_record_idx = ATOMIC_INIT(0);

/* Global array to record frameID for different PIDs at DRAWFRAME_END
 * Array size is 5, using round-robin when PID not found
 * Format: high 14 bits = PID % 16384, low 18 bits = frameID
 *
 * Lock-free design rationale:
 * - Each array element is int32, which is atomically read/written on all platforms
 * - We use READ_ONCE/WRITE_ONCE to prevent compiler optimizations and ensure
 *   single-copy atomicity (no torn reads/writes)
 * - The round-robin index uses atomic_t for safe concurrent increment
 * - Slight inconsistency (reading stale data) is acceptable for this use case
 *   since frameID is advisory information, not critical for correctness
 */
#define FRAMEID_RECORD_SIZE 5
#define FRAMEID_MASK 0x0003FFFF
static int frameid_records[FRAMEID_RECORD_SIZE];
static atomic_t frameid_record_idx = ATOMIC_INIT(0);
/* Dedicated rescue thread global variables */
static struct task_struct *sbe_rescue_thread;
static LIST_HEAD(sbe_rescue_request_queue);
static DEFINE_SPINLOCK(sbe_rescue_queue_lock);
static DECLARE_WAIT_QUEUE_HEAD(sbe_rescue_waitq);
static int sbe_rescue_condition;  /* Condition variable for wait_event, similar to condition_notifier_wq */

/* Request object pool to avoid frequent allocation */
#define SBE_RESCUE_REQUEST_POOL_SIZE 64
#define SBE_RESCUE_QUEUE_MAX_LENGTH SBE_RESCUE_REQUEST_POOL_SIZE  /* Maximum pending requests in queue */
#define SBE_RESCUE_REQUEST_TIMEOUT_MS 1000  /* Request timeout: 1 second */

static struct sbe_rescue_request sbe_rescue_request_pool[SBE_RESCUE_REQUEST_POOL_SIZE];
static DEFINE_SPINLOCK(sbe_rescue_request_pool_lock);
static unsigned long sbe_rescue_request_pool_bitmap[BITS_TO_LONGS(SBE_RESCUE_REQUEST_POOL_SIZE)];

/* Queue statistics for monitoring */
static atomic_t sbe_rescue_queue_length = ATOMIC_INIT(0);
static atomic_t sbe_rescue_pool_alloc_failures = ATOMIC_INIT(0);
static atomic_t sbe_rescue_queue_full_drops = ATOMIC_INIT(0);

/**
 * alloc_rescue_request - Allocate request from object pool
 *
 * Return: Request object pointer, NULL on failure
 */
static struct sbe_rescue_request *alloc_rescue_request(void)
{
	unsigned long flags;
	int idx;

	spin_lock_irqsave(&sbe_rescue_request_pool_lock, flags);

	idx = find_first_zero_bit(sbe_rescue_request_pool_bitmap,
					SBE_RESCUE_REQUEST_POOL_SIZE);
	if (idx >= SBE_RESCUE_REQUEST_POOL_SIZE) {
		spin_unlock_irqrestore(&sbe_rescue_request_pool_lock, flags);
		return NULL;  /* Pool is full */
	}

	set_bit(idx, sbe_rescue_request_pool_bitmap);
	spin_unlock_irqrestore(&sbe_rescue_request_pool_lock, flags);

	return &sbe_rescue_request_pool[idx];
}

/**
 * free_rescue_request - Free request object back to pool
 * @req: Request object pointer
 */
static void free_rescue_request(struct sbe_rescue_request *req)
{
	unsigned long flags;
	int idx;

	if (!req)
		return;

	idx = req - sbe_rescue_request_pool;
	if (idx < 0 || idx >= SBE_RESCUE_REQUEST_POOL_SIZE)
		return;

	spin_lock_irqsave(&sbe_rescue_request_pool_lock, flags);
	clear_bit(idx, sbe_rescue_request_pool_bitmap);
	spin_unlock_irqrestore(&sbe_rescue_request_pool_lock, flags);
}

/**
 * sbe_rescue_thread_fn - Dedicated rescue thread main function
 * @data: Unused
 *
 * Dequeues requests and directly calls corresponding callback methods
 */
static int sbe_rescue_thread_fn(void *data)
{
	struct sbe_rescue_request *req;
	struct sbe_rescue_request *tmp_req;
	unsigned long flags;
	unsigned long long now, age_ms;
	int queue_len, req_type, req_pid;
	struct sbe_rescue_request *invalid_reqs[32];  /* Buffer for invalid requests */
	int invalid_count;
	int i;
	int wait_ret;

	while (!kthread_should_stop()) {
		/* Wait for requests using condition variable (same pattern as sbe_kthread)
		 * This simple approach avoids race conditions and matches the proven design
		 * of sbe_notifier_wq_cb() in sbe_main.c
		 *
		 * NOTE: wait_event_interruptible can return:
		 *   0: condition became true (normal case)
		 *   -ERESTARTSYS: interrupted by signal
		 * We handle both cases by proceeding to check the queue state.
		 */
		/* coverity[double_unlock] - False positive: wait_event_interruptible
		 * manages sbe_rescue_waitq.lock internally
		 */
		wait_ret = wait_event_interruptible(sbe_rescue_waitq, sbe_rescue_condition);

		/* Even if interrupted by signal (wait_ret == -ERESTARTSYS), we still need
		 * to check and process any pending requests before potentially exiting.
		 * The kthread_should_stop() check at loop start handles thread termination.
		 * We explicitly ignore wait_ret here as we always want to process the queue.
		 */
		(void)wait_ret;  /* Explicitly mark as intentionally unused */

		/* Dequeue and validate request, skipping invalid ones within single lock section
		 * LOCK ACQUIRE: sbe_rescue_queue_lock is acquired here for every iteration
		 */
		/* coverity[missing_lock] - Lock is always acquired here regardless
		 * of wait_event_interruptible return value
		 */
		spin_lock_irqsave(&sbe_rescue_queue_lock, flags);

		/* Loop to find valid request, collecting invalid ones for cleanup outside lock */
		req = NULL;
		invalid_count = 0;
		while (!list_empty(&sbe_rescue_request_queue)) {
			tmp_req = list_first_entry(&sbe_rescue_request_queue,
									struct sbe_rescue_request, list);
			list_del(&tmp_req->list);

			/* Quick validation checks */
			now = sched_clock();
			age_ms = (now - tmp_req->enqueue_time) / 1000000;

			if (age_ms > SBE_RESCUE_REQUEST_TIMEOUT_MS) {
				/* Request timeout - collect for cleanup outside lock */
				queue_len = atomic_dec_return(&sbe_rescue_queue_length);
				frame_rescue_trace(
					"rescue_thread: request timeout type=%d pid=%d age=%llums (remaining=%d)\n",
						tmp_req->type, tmp_req->frame_boost ? tmp_req->frame_boost->pid : -1,
						age_ms, queue_len);
				/* Store in buffer with strict bounds check to prevent overflow */
				if (invalid_count < ARRAY_SIZE(invalid_reqs)) {
					invalid_reqs[invalid_count++] = tmp_req;
				} else {
					/* Buffer full - this should be rare, log warning */
					pr_warn("sbe_rescue: invalid buffer full, freeing immediately\n");
					free_rescue_request(tmp_req);
				}
				continue;
			}

			if (!tmp_req->frame_boost) {
				/* Invalid frame_boost - collect for cleanup outside lock */
				queue_len = atomic_dec_return(&sbe_rescue_queue_length);
				frame_rescue_trace("rescue_thread: NULL frame_boost type=%d (remaining=%d)\n",
						tmp_req->type, queue_len);
				/* Store in buffer with strict bounds check to prevent overflow */
				if (invalid_count < ARRAY_SIZE(invalid_reqs)) {
					invalid_reqs[invalid_count++] = tmp_req;
				} else {
					/* Buffer full - this should be rare, log warning */
					pr_warn("sbe_rescue: invalid buffer full, freeing immediately\n");
					free_rescue_request(tmp_req);
				}
				continue;
			}

			/* Found valid request */
			req = tmp_req;
			break;
		}

		/* Update condition based on queue state */
		if (list_empty(&sbe_rescue_request_queue))
			sbe_rescue_condition = 0;

		/* LOCK RELEASE: sbe_rescue_queue_lock is released here for every iteration
		 * This unlock always pairs with the lock acquired above (after wait_event_interruptible)
		 * regardless of which path was taken through the queue processing logic.
		 */
		/* coverity[double_unlock] - False positive: lock is always held at this point, acquired above */
		spin_unlock_irqrestore(&sbe_rescue_queue_lock, flags);

		/* Free invalid requests outside the lock with safe iteration */
		for (i = 0; i < invalid_count && i < ARRAY_SIZE(invalid_reqs); i++) {
			if (invalid_reqs[i])  /* Extra safety: check for NULL */
				free_rescue_request(invalid_reqs[i]);
		}

		/* If no valid request found, go back to waiting */
		if (!req)
			continue;

		/* Save request info before processing (for trace after free) */
		req_type = req->type;
		req_pid = req->frame_boost->pid;

		/* Call corresponding callback based on request type */
		switch (req->type) {
		case SBE_RESCUE_REQ_HALF:
			sbe_do_frame_rescue_half(req->frame_boost);
			break;

		case SBE_RESCUE_REQ_ONE:
			sbe_do_frame_rescue_one(req->frame_boost);
			break;

		case SBE_RESCUE_REQ_TIMEOUT:
			sbe_do_rescue_timeout_work(req->frame_boost);
			break;

		case SBE_RESCUE_REQ_BUFFER_FILTER:
			sbe_do_frame_rescue_buffer_filter(req->frame_boost);
			break;

		default:
			frame_rescue_trace("rescue_thread: Unknown request type=%d\n",
					req->type);
			break;
		}

		/* Free request object and update queue length */
		free_rescue_request(req);
		queue_len = atomic_dec_return(&sbe_rescue_queue_length);

		/* Trace processing completion with queue status (use saved values) */
		frame_rescue_trace("rescue_thread: processed type=%d pid=%d (remaining=%d)\n",
				req_type, req_pid, queue_len);
	}

	return 0;
}

/**
 * sbe_rescue_queue_request - Enqueue rescue request to dedicated thread
 * @frame_boost: frame_boost pointer
 * @type: Request type
 *
 * Adds request to dedicated thread's queue
 */
static void sbe_rescue_queue_request(struct sbe_frame_boost *frame_boost,
					enum sbe_rescue_request_type type)
{
	struct sbe_rescue_request *req;
	unsigned long flags;
	int queue_len;

	if (!frame_boost) {
		frame_rescue_trace("queue_request: NULL frame_boost for type=%d\n", type);
		return;
	}

	/* Check if thread is running */
	if (!sbe_rescue_thread) {
		frame_rescue_trace("queue_request: rescue thread not running\n");
		return;
	}

	/* Check queue length limit to prevent unbounded growth
	 * Note: We still wake up the thread even when dropping requests to ensure
	 * it processes existing requests in the queue. This prevents a race condition
	 * where the thread might be sleeping while the queue has pending requests.
	 */
	queue_len = atomic_read(&sbe_rescue_queue_length);
	if (queue_len >= SBE_RESCUE_QUEUE_MAX_LENGTH) {
		atomic_inc(&sbe_rescue_queue_full_drops);
		frame_rescue_trace("queue_request: queue full (len=%d), dropping type=%d\n",
				queue_len, type);
		/* Set condition and wake up thread to process existing queue
		 * even though we're dropping this request. This ensures the thread
		 * will wake up and process pending requests in the queue.
		 */
		spin_lock_irqsave(&sbe_rescue_queue_lock, flags);
		sbe_rescue_condition = 1;
		spin_unlock_irqrestore(&sbe_rescue_queue_lock, flags);
		wake_up_interruptible(&sbe_rescue_waitq);
		return;
	}

	/* Allocate request from pool */
	req = alloc_rescue_request();
	if (!req) {
		atomic_inc(&sbe_rescue_pool_alloc_failures);
		frame_rescue_trace("queue_request: pool full, dropping type=%d (failures=%d)\n",
				type, atomic_read(&sbe_rescue_pool_alloc_failures));
		return;
	}

	/* Initialize request with timestamp */
	req->type = type;
	req->frame_boost = frame_boost;
	req->enqueue_time = sched_clock();  /* Record enqueue time */
	INIT_LIST_HEAD(&req->list);

	/* Add to queue and set condition variable */
	spin_lock_irqsave(&sbe_rescue_queue_lock, flags);
	list_add_tail(&req->list, &sbe_rescue_request_queue);
	sbe_rescue_condition = 1;
	queue_len = atomic_inc_return(&sbe_rescue_queue_length);
	spin_unlock_irqrestore(&sbe_rescue_queue_lock, flags);

	/* Trace queue status for monitoring */
	frame_rescue_trace("queue_request: type=%d pid=%d queued (len=%d/%d, pool_fail=%d, drops=%d)\n",
			type, frame_boost->pid, queue_len, SBE_RESCUE_QUEUE_MAX_LENGTH,
			atomic_read(&sbe_rescue_pool_alloc_failures),
			atomic_read(&sbe_rescue_queue_full_drops));

	/* Wake up dedicated thread */
	wake_up_interruptible(&sbe_rescue_waitq);
}

int sbe_get_rescue_task_thread_pid(void)
{
	if (sbe_rescue_thread)
		return sbe_rescue_thread->pid ? sbe_rescue_thread->pid : -1;
	else
		return -1;
}

/**
 * update_frame_rescue_feature_option - Decode and cache feature flags
 * @options: Additional dynamic rescue options to OR with frame_rescue_mode
 *
 * Combines the module parameter 'frame_rescue_mode' with the provided options
 * and updates internal per-feature enable switches used by the rescue logic
 * (e.g. second rescue, traversal, buffer filter, running rescue, margin, etc.).
 *
 * Context: Any. No locking required. Only updates file-local flags.
 */
void update_frame_rescue_feature_option(int options)
{
	int mode = (options | frame_rescue_mode);

	if(!frame_rescue_enable)
		return;

	is_second_rescue_enable = (mode & DYNAMIC_RESCUE_SECOND_RESCUE);
	is_traversal_dynamic_enable = (mode & DYNAMIC_RESCUE_TRAVERSAL);
	is_traversal_heavy_enable = (mode & DYNAMIC_RESCUE_TRAVERSAL_HEAVY);
	is_continue_rescue_enable = (mode & DYNAMIC_RESCUE_CONTINUE_RESCUE);
	is_buffer_filter_enable = (mode & DYNAMIC_RESCUE_BUFFER_FILTER);
	is_running_rescue_enable = (mode & DYNAMIC_RESCUE_RUNNING_RESCUE);
	is_margin_enable = (mode & DYNAMIC_RESCUE_MARGIN);

}

int get_frame_rescue_enable(void)
{
	return frame_rescue_enable;
}

static void alloc_frame_boost(struct sbe_frame_boost *tmp,
		struct sbe_timer_pool_item *item, int init_timer)
{
	if (tmp) {
		tmp->last_vsync_id = 0; /* last received vsync ID */
		tmp->last_vsync_ts = 0; /* last received vsync time */
		tmp->half_work_vsync_id = 0; /* vsync ID for half work validation */
		tmp->one_work_vsync_id = 0;  /* vsync ID for one work validation */
		tmp->rescue_next_frame = 0;
		tmp->update_frame_id = 0;
		tmp->vsync_boost_active = 0;
		tmp->buffer_filter_lead_drop_count = 0;
		tmp->buffer_filter_disable = 0;

		/* Initialize dynamic checkpoint adjustment fields */
		tmp->scroll_count = 0;
		tmp->frame_count = 0;
		tmp->current_scroll_heavy_frame_count = 0;
		tmp->current_scroll_half_rescue_count = 0;
		tmp->dynamic_half_offset_adjustment = 0;
		tmp->heavy_frame_threshold_ns = 0;

		tmp->buffer_filter_active = 0;
		tmp->buffer_filter_vsync_id = 0;
		tmp->buffer_filter_rescue_type = 0;
		tmp->buffer_filter_rescue_start_time = 0;
		tmp->rescue_timeout_active = 0;

		/* Gen counters: gen=0, fired_gen=U32_MAX (sentinel)
		 * Ensures stale work after alloc sees mismatch (U32_MAX != 0)
		 */
		tmp->half_work_gen = 0;
		tmp->half_work_fired_gen = U32_MAX;
		tmp->one_work_gen = 0;
		tmp->one_work_fired_gen = U32_MAX;
		tmp->rescue_timeout_gen = 0;
		tmp->rescue_timeout_fired_gen = U32_MAX;
		tmp->buffer_filter_gen = 0;
		tmp->buffer_filter_fired_gen = U32_MAX;
	}

	if (tmp && item && init_timer
			&& (atomic_cmpxchg(&item->timer_init, 0, 1) == 0)) {
		/* Initialize timers */
		hrtimer_setup(&tmp->vsync_boost_half, &sbe_frame_rescue_timer_half_callback,
				CLOCK_MONOTONIC, HRTIMER_MODE_REL);
		hrtimer_setup(&tmp->vsync_boost_one, &sbe_frame_rescue_timer_one_callback,
				CLOCK_MONOTONIC, HRTIMER_MODE_REL);
		/* Initialize rescue timeout timer */
		hrtimer_setup(&tmp->rescue_timeout_timer, &sbe_frame_rescue_timeout_callback,
				CLOCK_MONOTONIC, HRTIMER_MODE_REL);

		/* Initialize buffer filter timer */
		hrtimer_setup(&tmp->buffer_filter_timer, &sbe_frame_rescue_buffer_filter_callback,
				CLOCK_MONOTONIC, HRTIMER_MODE_REL);
	}
}

static int alloc_frame_boost_of_render(struct sbe_render_info *owner)
{
	struct sbe_frame_boost *tmp;

	if (!owner)
		return -EINVAL;

	tmp = kmem_cache_alloc(sbe_frame_boost_cachep, GFP_ATOMIC);

	alloc_frame_boost(tmp, NULL, 0);
	if (tmp) {
		tmp->pid = owner->pid;
		tmp->tgid = owner->tgid;
		tmp->ownerId = owner->ownerId;
		tmp->bufferId = owner->buffer_id;
		tmp->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;
		owner->frame_boost = tmp;
		return 0;
	}
	return -EINVAL;
}

static void alloc_frame_boost_of_item(struct sbe_timer_pool_item *item, int init_timer)
{

	if (!item || !item->fb)
		return;

	alloc_frame_boost(item->fb, item, init_timer);

	item->fb->pid = item->pid;
	item->fb->tgid = item->tgid;
	item->fb->ownerId = item->ownerId;
	item->fb->bufferId = item->bufferId;
	item->fb->timer_pool_index = item->pool_index;
}

static void free_frame_boost_of_item(struct sbe_timer_pool_item *item)
{
	struct sbe_frame_boost *fb;

	if (!item || !item->fb)
		return;

	fb = item->fb;

	if (atomic_cmpxchg(&item->timer_init, 1, 0) == 1) {
		/* Timers were initialized, cancel them before resetting */
		frame_rescue_trace("cancel_free_frame: pid=%d cancelled vsync boost timers vsyncId=%llu\n",
			fb->pid, fb->last_vsync_id);
		hrtimer_cancel(&fb->vsync_boost_half);
		hrtimer_cancel(&fb->vsync_boost_one);
		hrtimer_cancel(&fb->rescue_timeout_timer);
		hrtimer_cancel(&fb->buffer_filter_timer);
	}

	/* Reset the frame_boost variables instead of freeing memory */
	fb->last_vsync_id = 0;
	fb->last_vsync_ts = 0;
	fb->half_work_vsync_id = 0;
	fb->one_work_vsync_id = 0;
	fb->rescue_next_frame = 0;
	fb->update_frame_id = 0;
	fb->vsync_boost_active = 0;
	fb->buffer_filter_lead_drop_count = 0;
	fb->buffer_filter_disable = 0;

	/* Reset dynamic checkpoint adjustment fields */
	fb->scroll_count = 0;
	fb->frame_count = 0;
	fb->current_scroll_heavy_frame_count = 0;
	fb->current_scroll_half_rescue_count = 0;
	fb->dynamic_half_offset_adjustment = 0;
	fb->heavy_frame_threshold_ns = 0;

	fb->buffer_filter_active = 0;
	fb->buffer_filter_vsync_id = 0;
	fb->rescue_timeout_active = 0;

	/* Reset tracking fields */
	fb->pid = 0;
	fb->tgid = 0;
	fb->ownerId = 0;
	fb->bufferId = 0;
	fb->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;

	/* Sync cancel complete — safe to reset gen counters.
	 * Use gen=0, fired_gen=U32_MAX (sentinel) to ensure any
	 * residual reference sees mismatch.
	 */
	fb->half_work_gen = 0;
	fb->half_work_fired_gen = U32_MAX;
	fb->one_work_gen = 0;
	fb->one_work_fired_gen = U32_MAX;
	fb->rescue_timeout_gen = 0;
	fb->rescue_timeout_fired_gen = U32_MAX;
	fb->buffer_filter_gen = 0;
	fb->buffer_filter_fired_gen = U32_MAX;
}

/**
 * sbe_frame_boost_pool_init - Initialize the frame boost pool
 *
 * Initializes all pool items with timers and work structures.
 * Should be called during module initialization.
 *
 * Return: 0 on success, negative error code on failure
 */
int sbe_frame_boost_pool_init(void)
{
	int i;
	struct sbe_timer_pool_item *item;

	/* Fix: Initialize kmem_cache for sbe_frame_boost first */
	sbe_frame_boost_cachep = kmem_cache_create("sbe_frame_boost",
		sizeof(struct sbe_frame_boost), 0,
		SLAB_HWCACHE_ALIGN | SLAB_PANIC, NULL);
	if (!sbe_frame_boost_cachep) {
		frame_rescue_alloc_fail = 1;
		return -ENOMEM;
	}

	for (i = 0; i < FRAME_BOOST_POOL_SIZE; i++) {
		item = &frame_boost_pool[i];

		/* Initialize tracking fields */
		atomic_set(&item->in_use, 0);
		atomic_set(&item->timer_init, 0);
		item->pool_index = i;
		item->pid = 0;
		item->tgid = 0;
		item->ownerId = 0;
		item->bufferId = 0;
		item->last_used_time = 0;  /* Initialize LRU timestamp */

		/* Allocate fb memory for this pool item */
		item->fb = kmem_cache_alloc(sbe_frame_boost_cachep, GFP_KERNEL);
		if (!item->fb) {
			/* Allocation failed, cleanup previously allocated items */
			int j;

			for (j = 0; j < i; j++) {
				if (frame_boost_pool[j].fb) {
					kmem_cache_free(sbe_frame_boost_cachep,
							frame_boost_pool[j].fb);
					frame_boost_pool[j].fb = NULL;
				}
			}
			kmem_cache_destroy(sbe_frame_boost_cachep);
			sbe_frame_boost_cachep = NULL;
			frame_rescue_alloc_fail = 1;
			return -ENOMEM;
		}

		/* Initialize the allocated fb structure */
		alloc_frame_boost(item->fb, item, 0);
		item->fb->pid = 0;
		item->fb->tgid = 0;
		item->fb->ownerId = 0;
		item->fb->bufferId = 0;
		item->fb->timer_pool_index = i;

		frame_rescue_trace("pool_init: initialized pool item %d with fb\n", i);
	}

	frame_rescue_alloc_fail = 0;
	return 0;
}

/**
 * sbe_frame_boost_pool_exit - Cleanup the frame boost pool
 *
 * Cancels all active timers and works in the pool.
 * Should be called during module exit.
 */
void sbe_frame_boost_pool_exit(void)
{
	int i;
	struct sbe_timer_pool_item *item;

	for (i = 0; i < FRAME_BOOST_POOL_SIZE; i++) {
		item = &frame_boost_pool[i];

		/* Cancel timers and reset variables */
		free_frame_boost_of_item(item);

		/* Free the fb memory allocated during init */
		if (item->fb) {
			kmem_cache_free(sbe_frame_boost_cachep, item->fb);
			item->fb = NULL;
		}

		/* Mark as free */
		atomic_set(&item->in_use, 0);
		item->pid = 0;
		item->tgid = 0;
		item->ownerId = 0;
		item->bufferId = 0;
		item->last_used_time = 0;  /* Reset LRU timestamp */
	}

	kmem_cache_destroy(sbe_frame_boost_cachep);
	sbe_frame_boost_cachep = NULL;

}

/**
 * sbe_rescue_thread_init - Initialize dedicated rescue thread
 *
 * Return: 0 on success, negative error code on failure
 */
static int sbe_rescue_thread_init(void)
{
	/* Initialize request object pool */
	memset(sbe_rescue_request_pool, 0, sizeof(sbe_rescue_request_pool));
	bitmap_zero(sbe_rescue_request_pool_bitmap, SBE_RESCUE_REQUEST_POOL_SIZE);

	/* Initialize condition variable */
	sbe_rescue_condition = 0;

	/* Create dedicated thread */
	sbe_rescue_thread = kthread_create(sbe_rescue_thread_fn, NULL, "sbe_rescue");
	if (IS_ERR(sbe_rescue_thread)) {
		pr_err("Failed to create sbe_rescue thread\n");
		return PTR_ERR(sbe_rescue_thread);
	}

	/* Set thread priority (optional) */
	set_user_nice(sbe_rescue_thread, -10);  /* Increase priority */

	/* Start thread */
	wake_up_process(sbe_rescue_thread);

	pr_info("sbe_rescue thread created successfully\n");
	return 0;
}

/**
 * sbe_rescue_thread_exit - Cleanup dedicated rescue thread
 */
static void sbe_rescue_thread_exit(void)
{
	struct sbe_rescue_request *req, *tmp;
	unsigned long flags;

	if (!sbe_rescue_thread)
		return;

	if (sbe_rescue_thread)
		kthread_stop(sbe_rescue_thread);

	/* Cleanup pending requests in queue */
	spin_lock_irqsave(&sbe_rescue_queue_lock, flags);
	list_for_each_entry_safe(req, tmp, &sbe_rescue_request_queue, list) {
		list_del(&req->list);
		free_rescue_request(req);
		atomic_dec(&sbe_rescue_queue_length);
	}
	spin_unlock_irqrestore(&sbe_rescue_queue_lock, flags);

	pr_info("sbe_rescue thread exited (queue_len=%d, pool_failures=%d, queue_drops=%d)\n",
		atomic_read(&sbe_rescue_queue_length),
		atomic_read(&sbe_rescue_pool_alloc_failures),
		atomic_read(&sbe_rescue_queue_full_drops));

	/* Reset statistics */
	atomic_set(&sbe_rescue_queue_length, 0);
	atomic_set(&sbe_rescue_pool_alloc_failures, 0);
	atomic_set(&sbe_rescue_queue_full_drops, 0);
}

/**
 * sbe_get_timer_item_from_pool_locked - Get a free frame_boost from pool
 * @owner: The render_info that will own this frame_boost
 * @pool_idx: Output parameter for the pool index
 *
 * Finds a free slot in the pool and marks it as in-use.
 *
 * Return: Pointer to frame_boost on success, NULL if pool is full
 */
struct sbe_timer_pool_item *sbe_get_timer_item_from_pool_locked(struct sbe_render_info *owner,
					      int *pool_idx)
{
	int i;
	struct sbe_timer_pool_item *item;
	unsigned long long current_time;
	int lru_idx = 0;
	unsigned long long oldest_time;
	struct sbe_timer_pool_item *lru_item;

	if (!owner || !pool_idx)
		return NULL;

	current_time = sbe_get_time();

	/* Find a free slot */
	for (i = 0; i < FRAME_BOOST_POOL_SIZE; i++) {
		item = &frame_boost_pool[i];

		if (atomic_cmpxchg(&item->in_use, 0, 1) == 0) {
			/* Successfully acquired this slot */
			/* Copy necessary data from owner */
			item->pid = owner->pid;
			item->tgid = owner->tgid;
			item->ownerId = owner->ownerId;
			item->bufferId = owner->buffer_id;
			item->last_used_time = current_time;

			*pool_idx = i;

			alloc_frame_boost_of_item(item, 0);

			frame_rescue_trace("get_pool: pid=%d acquired pool slot %d\n",
					owner->pid, i);

			return item;
		}
	}

	/* Pool is full - use LRU to find least recently used item */
	oldest_time = frame_boost_pool[0].last_used_time;

	/* Find the least recently used item */
	for (i = 1; i < FRAME_BOOST_POOL_SIZE; i++) {
		item = &frame_boost_pool[i];
		if (item->last_used_time < oldest_time) {
			oldest_time = item->last_used_time;
			lru_idx = i;
		}
	}

	lru_item = &frame_boost_pool[lru_idx];

	frame_rescue_trace("[SBE_FRAME_RESCUE] evicting LRU slot %d (pid=%d, last_used=%llu)\n",
			lru_idx, lru_item->pid, lru_item->last_used_time);

	/* Cancel any active timers/work for the evicted item */
	free_frame_boost_of_item(lru_item);

	/* Reuse this slot for the new owner */
	lru_item->pid = owner->pid;
	lru_item->tgid = owner->tgid;
	lru_item->ownerId = owner->ownerId;
	lru_item->bufferId = owner->buffer_id;
	lru_item->last_used_time = current_time;
	atomic_set(&lru_item->in_use, 1);

	*pool_idx = lru_idx;

	/* Reinitialize the frame_boost for the new owner */
	alloc_frame_boost_of_item(lru_item, 0);

	frame_rescue_trace("get_pool: pid=%d acquired LRU pool slot %d\n",
			owner->pid, lru_idx);

	return lru_item;
}

/**
 * sbe_put_timer_to_pool - Release a timer pool slot
 * @pool_idx: Index of the pool slot to release
 *
 * Marks the pool slot as free and clears its tracking information.
 * This should be called when a render_info is being destroyed or
 * when the timer is no longer needed.
 */
static void sbe_put_timer_to_pool(int pool_idx)
{
	struct sbe_timer_pool_item *item;
	unsigned long flags;

	if (pool_idx < 0 || pool_idx >= FRAME_BOOST_POOL_SIZE)
		return;

	spin_lock_irqsave(&frame_boost_pool_lock, flags);

	item = &frame_boost_pool[pool_idx];
	if (atomic_read(&item->in_use)) {
		free_frame_boost_of_item(item);
		atomic_set(&item->in_use, 0);
		item->pid = 0;
		item->tgid = 0;
		item->ownerId = 0;
		item->bufferId = 0;
		item->last_used_time = 0;

		frame_rescue_trace("put_pool: released pool slot %d\n", pool_idx);
	}

	spin_unlock_irqrestore(&frame_boost_pool_lock, flags);
}

static struct sbe_timer_pool_item *query_frame_boost_item_from_pool_locked(
		int pool_idx, int pid, int buffer_id)
{
	struct sbe_timer_pool_item *item;

	if (pid <=0 || pool_idx < 0 || pool_idx >= FRAME_BOOST_POOL_SIZE)
		return NULL;

	item = &frame_boost_pool[pool_idx];
	if (item->pid == pid && item->bufferId == buffer_id
			&& atomic_read(&item->in_use)) {
		item->last_used_time = sbe_get_time();
		return item;
	}
	return NULL;
}

static struct sbe_frame_boost *query_frame_boost_from_pool(
		int pool_idx, int pid, int buffer_id)
{
	struct sbe_timer_pool_item *item;
	unsigned long flags;

	if (pid <=0 || pool_idx < 0 || pool_idx >= FRAME_BOOST_POOL_SIZE)
		return NULL;

	spin_lock_irqsave(&frame_boost_pool_lock, flags);
	item = &frame_boost_pool[pool_idx];
	if (item->pid == pid && item->bufferId == buffer_id
			&& item->fb && atomic_read(&item->in_use)) {
		item->last_used_time = sbe_get_time();
		spin_unlock_irqrestore(&frame_boost_pool_lock, flags);
		return item->fb;
	}
	spin_unlock_irqrestore(&frame_boost_pool_lock, flags);
	return NULL;
}

/**
 * sbe_cancel_pool_timers_by_owner - Cancel all timers owned by render_info
 * @owner: The render_info whose timers should be cancelled
 *
 * Searches the pool for items owned by the given render_info and cancels
 * their timers and works.
 */
static void sbe_cancel_pool_timers_by_owner(struct sbe_render_info *owner)
{
	int pool_idx;
	struct sbe_timer_pool_item *item;
	unsigned long flags;

	if (!owner)
		return;

	pool_idx = owner->timer_pool_index;

	if (pool_idx < 0 || pool_idx >= FRAME_BOOST_POOL_SIZE)
		return;

	spin_lock_irqsave(&frame_boost_pool_lock, flags);
	item = &frame_boost_pool[pool_idx];

	if (item && item->pid == owner->pid && atomic_read(&item->in_use)) {
		free_frame_boost_of_item(item);
		atomic_set(&item->in_use, 0);
		item->pid = 0;
		item->tgid = 0;
		item->ownerId = 0;
		item->bufferId = 0;
		item->last_used_time = 0;
	}

	spin_unlock_irqrestore(&frame_boost_pool_lock, flags);
}

/**
 * sbe_frame_rescue_ensure_frame_boost - Ensure per-thread frame_boost is ready
 * @render_info: Render thread info
 *
 * Lazily allocates and initializes the frame_boost container (timers, works and
 * bookkeeping) attached to the render_info. Safe to call repeatedly.
 *
 * Return: 0 on success, -EINVAL if render_info is NULL, -ENOMEM on allocation failure.
 */
int sbe_frame_rescue_ensure_frame_boost(struct sbe_render_info *render_info)
{
	struct sbe_timer_pool_item *item;
	int pool_idx;
	int need_alloc = 0;
	unsigned long flags;

	if (!render_info || frame_rescue_alloc_fail)
		return -EINVAL;

	if(!render_info->frame_boost && alloc_frame_boost_of_render(render_info))
		return -ENOMEM;

	spin_lock_irqsave(&frame_boost_pool_lock, flags);

	item = query_frame_boost_item_from_pool_locked(render_info->timer_pool_index,
			render_info->pid, render_info->buffer_id);
	if (!item) {//there is no timer item  for this, new one
		item = sbe_get_timer_item_from_pool_locked(render_info, &pool_idx);
		if (item)
			need_alloc = 1;
	} else
		pool_idx = render_info->timer_pool_index;

	if (item) {
		if(need_alloc)
			alloc_frame_boost_of_item(item, 1);
		spin_unlock_irqrestore(&frame_boost_pool_lock, flags);
		render_info->timer_pool_index = pool_idx;
		return 0;
	}

	spin_unlock_irqrestore(&frame_boost_pool_lock, flags);

	if (pool_idx > 0)
		sbe_put_timer_to_pool(pool_idx);

	render_info->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;
	return -ENOMEM;
}


/**
 * sbe_record_frameid - Record frameID for a given PID at DRAWFRAME_END
 * @pid: Process ID
 * @frameid: Frame ID to record
 *
 * Records the frameID in a global array using PID as index.
 * Format: high 14 bits = PID % 16384, low 18 bits = frameID
 * This function is called when DRAWFRAME_END event occurs (start==2).
 */
static void sbe_record_frameid(int pid, int frameid)
{
	int pid_mod = pid & 0x3FFF;  /* Use bitwise AND instead of modulo (equivalent to % 16384) */
	int record_value;
	int idx;
	int i;
	int found = 0;
	int stored_record;

	/* Construct record value: high 14 bits = PID mod, low 18 bits = frameID */
	record_value = ((pid_mod & 0x3FFF) << PID_SHIFT) | (frameid & FRAMEID_MASK);

	/* First, try to find existing record for this PID (lock-free read) */
	for (i = 0; i < FRAMEID_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(frameid_records[i]);
		if (((stored_record >> PID_SHIFT) & 0x3FFF) == pid_mod) {
			WRITE_ONCE(frameid_records[i], record_value);
			found = 1;
			frame_rescue_trace("record_frameid: update pid=%d (mod=%d) frameid=%d at idx=%d",
					pid, pid_mod, frameid, i);
			break;
		}
	}

	/* If not found, use round-robin index (atomic increment) */
	if (!found) {
		idx = atomic_read(&frameid_record_idx);
		WRITE_ONCE(frameid_records[idx], record_value);
		/* Atomic increment with wrap-around using if instead of modulo */
		idx++;
		if (idx >= FRAMEID_RECORD_SIZE)
			idx = 0;
		atomic_set(&frameid_record_idx, idx);
		frame_rescue_trace("record_frameid: new pid=%d (mod=%d) frameid=%d at idx=%d",
				pid, pid_mod, frameid, idx);
	}
}

/**
 * sbe_query_frameid - Query frameID for a given PID
 * @pid: Process ID to query
 *
 * Queries the recorded frameID for the given PID at DRAWFRAME_END.
 *
 * Return: frameID if found, 0 if not found
 */
static int sbe_query_frameid(int pid)
{
	int pid_mod = pid & 0x3FFF;  /* Use bitwise AND instead of modulo (equivalent to % 16384) */
	int frameid = 0;
	int i;
	int stored_record;

	/* Search for matching PID (lock-free read) */
	for (i = 0; i < FRAMEID_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(frameid_records[i]);
		if (((stored_record >> PID_SHIFT) & 0x3FFF) == pid_mod) {
			frameid = stored_record & FRAMEID_MASK;
			break;
		}
	}

	return frameid;
}

/**
 * sbe_is_frameid_less_than_recorded - Check if frame_id is less than recorded frameID
 * @pid: Process ID to query
 * @frame_id: Frame ID to compare
 *
 * Compares the given frame_id with the recorded frameID for the specified PID.
 * This is useful for determining if a frame is older than the last recorded
 * DRAWFRAME_END frameID.
 *
 * Return: 1 if frame_id < recorded frameID, 0 otherwise (including when PID not found)
 */
static int sbe_is_frameid_less_than_recorded(int pid, int frame_id)
{
	int recorded_frameid;
	int masked_frame_id;

	recorded_frameid = sbe_query_frameid(pid);

	/* If no record found (recorded_frameid == 0), return 0 (not less than) */
	if (recorded_frameid == 0)
		return 0;

	/* Apply FRAMEID_MASK to frame_id for consistent comparison */
	masked_frame_id = frame_id & FRAMEID_MASK;

	/* Compare masked frame_id with recorded frameID */
	if (masked_frame_id < recorded_frameid) {
		frame_rescue_trace("is_frameid_less: pid=%d frame_id=%d (masked=%d) < recorded=%d\n",
				pid, frame_id, masked_frame_id, recorded_frameid);
		return 1;
	}

	return 0;
}

/*--------------- buffer filter start ---------------*/

/**
 * sbe_frame_rescue_cancel_buffer_filter - Cancel buffer filter timer and work
 * @render_info: Render thread info
 *
 * Stops buffer filter timer and its pending work if active.
 */
static void sbe_frame_rescue_cancel_buffer_filter(struct sbe_render_info *render_info)
{
	struct sbe_frame_boost *frame_boost;

	if (!render_info || !frame_rescue_enable)
		return;

	frame_boost = query_frame_boost_from_pool(render_info->timer_pool_index,
			render_info->pid, render_info->buffer_id);
	if (!frame_boost)
		return;

	if (frame_boost->buffer_filter_active) {
		frame_rescue_trace("cancel_bf: pid=%d cancelled buffer filter timer vsyncId=%llu\n",
				frame_boost->pid, frame_boost->buffer_filter_vsync_id);
		hrtimer_cancel(&frame_boost->buffer_filter_timer);

		frame_boost->buffer_filter_active = 0;
		frame_boost->buffer_filter_vsync_id = 0;
		frame_boost->buffer_filter_rescue_type = 0;
		frame_boost->buffer_filter_rescue_start_time = 0;

		sbe_systrace_c(render_info->pid, render_info->buffer_id, 0,
			"[ux]buffer_filter_active");
	}
}

/**
 * sbe_frame_rescue_start_buffer_filter - Start buffer filter timer
 * @render_info: Render thread info
 * @vsync_id: VSync sequence ID
 * @frame_id: Frame ID
 *
 * Starts the buffer filter timer with delay of target_time.
 * This timer will trigger a delayed rescue with RESCUE_TYPE_SECOND_RESCUE.
 *
 * Return: 0 on success, negative error code on failure
 */
static int sbe_frame_rescue_start_buffer_filter(struct sbe_render_info *render_info,
				unsigned long long vsync_id, unsigned long long frame_id)
{
	struct sbe_frame_boost *pool_fb;
	unsigned long long buffer_filter_delay_ns;

	if (!render_info)
		return -EINVAL;

	pool_fb = query_frame_boost_from_pool(render_info->timer_pool_index,
			render_info->pid, render_info->buffer_id);
	if (!pool_fb)
		return -EINVAL;

	if (render_info->target_time_ns <=0 && render_info->target_fps > 0)
		render_info->target_time_ns = div_u64(1000000000, render_info->target_fps);

	/* Calculate delay as target_time */
	buffer_filter_delay_ns = buffer_filter_delay * render_info->target_time_ns;

	/* Cancel any existing buffer filter timer */
	sbe_frame_rescue_cancel_buffer_filter(render_info);

	/* Sync parameters to pool object before starting timer */
	pool_fb->buffer_filter_active = 1;
	pool_fb->buffer_filter_vsync_id = vsync_id;
	pool_fb->buffer_filter_gen++;

	/* Start buffer filter timer using pool object */
	hrtimer_start(&pool_fb->buffer_filter_timer,
			ns_to_ktime(buffer_filter_delay_ns), HRTIMER_MODE_REL);

	frame_rescue_trace("start_bf: pid=%d vsyncId=%llu frame_id=%llu delay=%llu buf_cnt=%d\n",
			render_info->pid, vsync_id, frame_id, buffer_filter_delay_ns,
			render_info->cur_buffer_count);

	sbe_systrace_c(render_info->pid, render_info->buffer_id, render_info->cur_buffer_count,
		"[ux]buffer_filter_active");

	return 0;
}

static int sbe_frame_rescue_filter(struct sbe_render_info *render_info, int rescue_type,
				unsigned long long frame_id)
{
	unsigned long long vsync_id;
	unsigned long long rescue_start_time;

	//before rescue check buffer count
	if (!render_info || render_info->target_fps <= 90
			|| buffer_filter_threshold < 1
			|| render_info->cur_buffer_count < buffer_filter_threshold)
		return 0;

	if (render_info->frame_boost && render_info->frame_boost->buffer_filter_disable > 0){
		frame_rescue_trace("buffer_filter dynamic disable pid=%d, frame_id=%llu, disable=%d",
					render_info->pid, frame_id, render_info->frame_boost->buffer_filter_disable);
		return 0;
	}

	if ((rescue_type & RESCUE_TYPE_RUNNING) != 0// running check
			|| (rescue_type & RESCUE_TYPE_TRAVERSAL_OVER_VSYNC) != 0
			|| (rescue_type & RESCUE_TYPE_DRAW_FRAME) != 0) {//onecheck
		struct sbe_frame_boost *pool_fb = query_frame_boost_from_pool(
				render_info->timer_pool_index, render_info->pid, render_info->buffer_id);

		frame_rescue_trace("buffer_filter pid=%d, frame_id=%llu, type=0x%x",
					render_info->pid, frame_id, rescue_type);
		vsync_id = pool_fb ? pool_fb->last_vsync_id : 0;

		/* Record rescue_type and rescue_start_time when buffer filter is triggered */
		rescue_start_time = sbe_get_time();
		if (pool_fb) {
			pool_fb->buffer_filter_rescue_type = rescue_type;
			pool_fb->buffer_filter_rescue_start_time = rescue_start_time;
			frame_rescue_trace("buffer_filter save: pid=%d type=0x%x start_time=%llu",
					render_info->pid, rescue_type, rescue_start_time);
		}

		/* Start buffer filter timer for delayed rescue */
		sbe_frame_rescue_start_buffer_filter(render_info, vsync_id, frame_id);

		return 1;
	}
	return 0;
}

/**
 * sbe_do_frame_rescue_buffer_filter - Work handler for buffer filter rescue
 * @frame_boost: Pointer to the frame boost structure
 *
 * Runs in process context when the buffer_filter timer fires. Validates the
 * saved vsync_id to drop stale work and performs rescue with RESCUE_TYPE_SECOND_RESCUE.
 *
 * Context: Process context. Takes and releases sbe_tree_lock.
 * Return: void
 */
static void sbe_do_frame_rescue_buffer_filter(struct sbe_frame_boost *frame_boost)
{
	struct sbe_render_info *render_info = NULL;
	long long frame_id;
	int pool_idx;

	if (!frame_boost) {
		frame_rescue_trace("[FRAME_RESCUE] buffer_filter_work: frame_boost is NULL\n");
		return;
	}

	/* Get pool item to access owner and index */
	pool_idx = frame_boost->timer_pool_index;

	sbe_get_tree_lock(__func__);

	/* Gen pairing check: reject stale work from previous buffer_filter arm */
	if (frame_boost->buffer_filter_fired_gen != frame_boost->buffer_filter_gen) {
		frame_rescue_trace("buffer_filter_work: stale gen fired=%u cur=%u, skip\n",
				frame_boost->buffer_filter_fired_gen,
				frame_boost->buffer_filter_gen);
		sbe_put_tree_lock(__func__);
		return;
	}

	render_info = sbe_get_render_info(frame_boost->pid, frame_boost->bufferId, 0);
	if (!render_info) {
		frame_rescue_trace("buffer_filter_work: render_info is NULL (pool_idx=%d)\n",
				pool_idx);
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	/* Verify this pool item still belongs to this render_info */
	if (pool_idx != render_info->timer_pool_index) {
		frame_rescue_trace("buffer_filter_work: owner mismatch (pool_idx=%d)\n",
				pool_idx);
		render_info->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	/* Get current frame_id */
	frame_id = render_info->cur_frame_id > 0 ?
			render_info->cur_frame_id : frame_boost->last_vsync_id;

	frame_rescue_trace("buffer_filter_work: pid=%d frame_id=%lld buf_cnt=%d\n",
			render_info->pid, frame_id,
			render_info->cur_buffer_count);
	if (frame_boost->buffer_filter_vsync_id > 0
			&& frame_boost->buffer_filter_vsync_id < frame_id) {
		frame_boost->buffer_filter_active = 0;
		frame_boost->buffer_filter_vsync_id = 0;
		frame_boost->buffer_filter_rescue_type = 0;
		frame_boost->buffer_filter_rescue_start_time = 0;
		sbe_systrace_c(render_info->pid, render_info->buffer_id, 0,
			"[ux]buffer_filter_active");
		sbe_put_tree_lock(__func__);
		return;
	}

	/* Check cur_buffer_count, if it's 5, re-trigger timer; otherwise do rescue
	 * Logic:
	 * - buffer_count >= 5: Buffer is still sufficient,just re-trigger timer to continue monitoring
	 * - buffer_count < 5: Buffer is decreasing, execute rescue immediately
	 */
	if (render_info->cur_buffer_count >= buffer_filter_threshold) {
		frame_rescue_trace("buffer_filter_work: re-trigger timer pid=%d frame_id=%lld\n",
				render_info->pid, frame_id);

		/* Re-start buffer filter timer for delayed rescue, don't execute rescue yet */
		sbe_frame_rescue_start_buffer_filter(render_info, frame_id, frame_id);
	} else {
		int rescue_type = RESCUE_TYPE_SECOND_RESCUE | RESCUE_TYPE_MAX_ENHANCE;

		/* Buffer count < 5, execute rescue now */
		frame_rescue_trace("buffer_filter_work: buf_cnt=%d < 5, rescue pid=%d frame_id=%lld\n",
				render_info->cur_buffer_count, render_info->pid, frame_id);

		/* Execute rescue with RESCUE_TYPE_SECOND_RESCUE */
		sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_START, 0,
				rescue_type, 0, frame_id);

		/* Clear buffer_filter_active after rescue */
		sbe_systrace_c(render_info->pid, render_info->buffer_id, 0,
			"[ux]buffer_filter_active");

		frame_boost->buffer_filter_active = 0;
		frame_boost->buffer_filter_vsync_id = 0;
		frame_boost->buffer_filter_rescue_type = 0;
		frame_boost->buffer_filter_rescue_start_time = 0;
	}

	sbe_put_tree_lock(__func__);

}

/**
 * sbe_frame_rescue_on_buffer_count_update - React to buffer count change
 * @render_info: Render thread info (caller holds sbe_tree_lock)
 * @count: New buffer count value
 *
 * When buffer count drops below buffer_filter_threshold while a buffer
 * filter timer is pending, cancel the timer and trigger rescue immediately.
 * This avoids the latency of waiting for the timer to fire when buffers
 * are being consumed faster than expected.
 */
void sbe_frame_rescue_on_buffer_count_update(struct sbe_render_info *render_info,
				int count)
{
	struct sbe_frame_boost *pool_fb;
	long long frame_id;

	if (!render_info || !frame_rescue_enable || !is_buffer_filter_enable
			|| count >= buffer_filter_threshold)
		return;

	pool_fb = query_frame_boost_from_pool(render_info->timer_pool_index,
			render_info->pid, render_info->buffer_id);
	if (!pool_fb || !pool_fb->buffer_filter_active)
		return;

	frame_id = render_info->cur_frame_id > 0 ?
			render_info->cur_frame_id : pool_fb->last_vsync_id;

	frame_rescue_trace("bf_early: pid=%d buf_cnt=%d < %d, cancel filter and rescue frame_id=%lld\n",
			render_info->pid, count, buffer_filter_threshold, frame_id);

	/* Cancel pending buffer filter timer */
	sbe_frame_rescue_cancel_buffer_filter(render_info);

	/* Trigger rescue immediately with saved rescue type */
	sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_START, 0,
			RESCUE_TYPE_SECOND_RESCUE | RESCUE_TYPE_MAX_ENHANCE,
			0, frame_id);
}

/**
 * sbe_frame_rescue_buffer_filter_callback - Buffer filter hrtimer callback
 * @timer: The hrtimer instance for buffer filter
 *
 * Captures the current vsync_id into buffer_filter_vsync_id and schedules
 * the buffer filter work for processing in process context.
 *
 * Return: HRTIMER_NORESTART
 */
static enum hrtimer_restart sbe_frame_rescue_buffer_filter_callback(struct hrtimer *timer)
{
	struct sbe_frame_boost *frame_boost;

	frame_boost = container_of(timer, struct sbe_frame_boost, buffer_filter_timer);
	if (!frame_boost) {
		frame_rescue_trace("[FRAME_RESCUE] buffer_filter_callback: frame_boost is NULL\n");
		return HRTIMER_NORESTART;
	}

	/* Capture gen for pairing validation in work handler */
	frame_boost->buffer_filter_fired_gen = frame_boost->buffer_filter_gen;

	/* Queue request for buffer filter rescue */
	sbe_rescue_queue_request(frame_boost, SBE_RESCUE_REQ_BUFFER_FILTER);

	return HRTIMER_NORESTART;
}

/*--------------- buffer filter end ---------------*/

/**
 * sbe_frame_rescue_cancel_rescue - Cancel vsync-boost timers and works
 * @render_info: Render thread info
 *
 * Stops half/one VSync timers and their pending works if active. Also clears
 * vsync_boost_active and last_vsync_id.
 */
static void sbe_frame_rescue_cancel_rescue(struct sbe_render_info *render_info)
{
	struct sbe_frame_boost *rescue;

	if (!render_info || !frame_rescue_enable)
		return;

	rescue = query_frame_boost_from_pool(render_info->timer_pool_index,
		render_info->pid, render_info->buffer_id);

	if (rescue && rescue->vsync_boost_active) {
		frame_rescue_trace("cancel_rescue: pid=%d cancelled vsync boost timers vsyncId=%llu\n",
			render_info->pid, rescue->last_vsync_id);
		hrtimer_cancel(&rescue->vsync_boost_half);
		hrtimer_cancel(&rescue->vsync_boost_one);

		rescue->vsync_boost_active = 0;
		rescue->last_vsync_id = 0;
	}
}

/**
 * sbe_frame_rescue_cancel_timeout - Cancel rescue-timeout timer and work
 * @render_info: Render thread info
 *
 * Cancels the scheduled rescue timeout hrtimer/work and clears the
 * rescue_timeout_active flag if set.
 */
static void sbe_frame_rescue_cancel_timeout(struct sbe_render_info *render_info)
{
	struct sbe_frame_boost *rescue;

	if (!render_info || !frame_rescue_enable)
		return;

	rescue = query_frame_boost_from_pool(render_info->timer_pool_index,
			render_info->pid, render_info->buffer_id);

	if (rescue && rescue->rescue_timeout_active) {
		/* Cancel any pending rescue-timeout timer */
		frame_rescue_trace("cancel: pid=%d cancelled rescue_timeout timers vsyncId=%llu\n",
				render_info->pid, rescue->last_vsync_id);
		hrtimer_cancel(&rescue->rescue_timeout_timer);

		rescue->rescue_timeout_active = 0;
	}
}

/**
 * sbe_frame_rescue_start_timers - Arm rescue timers for the current VSync
 * @render_info: Render thread info
 * @vsync_id: VSync sequence ID captured at start
 * @offset: Nanoseconds already elapsed in current frame budget (may be 0)
 * @target_fps: Target FPS to derive frame interval
 *
 * Computes half/one-VSync deadlines from the target frame interval and module
 * offsets, cancels any previous timers, and starts new hrtimers. When timers
 * fire they schedule process-context works to run the rescue checks.
 *
 * Context: Caller holds sbe_tree_lock. Uses async cancel to avoid deadlock.
 *
 * Return: 0 on success or -EINVAL on invalid parameters.
 */
static int sbe_frame_rescue_start_timers(struct sbe_render_info *render_info,
				unsigned long long vsync_id, long long offset,
				int target_fps, int skip_half)
{
	unsigned long long frame_interval;
	unsigned long long timer1_delay_ns;
	unsigned long long timer2_delay_ns;
	int half_offset;
	int one_offset;
	struct sbe_frame_boost *pool_fb;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return -EINVAL;

	if (!target_fps || target_fps < 10) {
		frame_rescue_trace("start_timers: invalid target_fps=%d\n", target_fps);
		return -EINVAL;
	}

	/* Clamp offset values to valid range [0, 100] */
	half_offset = rescue_half_p;
	if (half_offset < 0)
		half_offset = 0;
	else if (half_offset > 100)
		half_offset = 100;

	/* Apply dynamic checkpoint adjustment if enabled */
	if (dynamic_checkpoint_enable && render_info->frame_boost &&
			render_info->frame_boost->dynamic_half_offset_adjustment < 0) {
		half_offset += render_info->frame_boost->dynamic_half_offset_adjustment;
		if (half_offset < 0)
			half_offset = 0;
		frame_rescue_trace("start_timers: dynamic adjustment applied, new half_offset=%d\n",
				half_offset);
	}

	one_offset = rescue_one_p;
	if (rescue_one_offset > 0)
		one_offset = one_offset - rescue_one_offset;

	if (one_offset < half_offset || one_offset > 100)
		one_offset = 100;

	if (is_traversal_dynamic_enable && one_offset > 70)
		one_offset = 70;

	/* Calculate timer delays based on target FPS and offset parameters */
	frame_interval = render_info->target_time_ns;

	if (offset >= frame_interval) {
		timer1_delay_ns = 0;
		timer2_delay_ns = 100000;//0.1ms
	} else {
		timer1_delay_ns = div_u64(frame_interval * half_offset, 100) - offset;
		timer2_delay_ns = div_u64(frame_interval * one_offset, 100) - offset;
		if (timer1_delay_ns <= 0)
			timer1_delay_ns = 500000;

		if (timer2_delay_ns <= 0)
			timer2_delay_ns = 500000;
		// 2 timer too close(1ms), stop timer1, using timer2
		if ((timer2_delay_ns - timer1_delay_ns) < 1000000)
			timer1_delay_ns = 0;
	}


	/* Ensure frame_boost is initialized */
	if (sbe_frame_rescue_ensure_frame_boost(render_info)) {
		frame_rescue_trace("start_timers: failed to allocate frame_boost\n");
		return -EINVAL;
	}

	/* Cancel any existing timers and pending work */
	sbe_frame_rescue_cancel_rescue(render_info);

	/* Get pool object for timer operations */
	pool_fb = query_frame_boost_from_pool(render_info->timer_pool_index,
			render_info->pid, render_info->buffer_id);
	if (!pool_fb) {
		frame_rescue_trace("start_timers: failed to get pool object\n");
		return -EINVAL;
	}

	/* Sync parameters to pool object (single source of truth for timer fields) */
	pool_fb->vsync_boost_active = 1;
	pool_fb->last_vsync_id = vsync_id;
	pool_fb->half_check_delay = timer1_delay_ns;
	pool_fb->one_check_delay = timer2_delay_ns;
	/* Assign vsync_id directly here for both normal start and overlap frame handling */
	pool_fb->half_work_vsync_id = render_info->cur_frame_id;
	pool_fb->one_work_vsync_id = render_info->cur_frame_id;

	/* Increment gen to logically cancel any stale work from previous arm */
	pool_fb->half_work_gen++;
	pool_fb->one_work_gen++;

	/* Start timers using pool object */
	if(!skip_half && timer1_delay_ns > 0)
		hrtimer_start(&pool_fb->vsync_boost_half,
				ns_to_ktime(timer1_delay_ns), HRTIMER_MODE_REL);

	hrtimer_start(&pool_fb->vsync_boost_one,
		ns_to_ktime(timer2_delay_ns), HRTIMER_MODE_REL);

	frame_rescue_trace("start_timer:pid=%d Id=%llu half=%llu(%d%%) one=%llu(%d%%) offset=%lld\n",
			render_info->pid, vsync_id, timer1_delay_ns, half_offset,
			timer2_delay_ns, one_offset, offset);

	return 0;
}

/**
 * sbe_frame_rescue_half_check - Half VSync rescue check logic
 * @render_info: Pointer to render info structure
 *
 * Core logic for half VSync rescue decision making.
 * This function contains the main rescue decision logic.
 *
 * Return: 0 on success, negative error code on failure
 */
static int sbe_frame_rescue_half_check(struct sbe_render_info *render_info,
		unsigned long long delay)
{
	int rescue_type = 0;
	int rescue_mode = SBE_RESCUE_MODE_START;
	int frame_step;
	struct hwui_frame_info *frame_info;
	long long frame_id;
	int is_heavy_frame = 0;
	struct sbe_frame_boost *pool_fb;
	unsigned long long last_vsync_id;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return -EINVAL;

	/* Get current frame_id and find corresponding frame_info */
	pool_fb = query_frame_boost_from_pool(
			render_info->timer_pool_index, render_info->pid, render_info->buffer_id);
	last_vsync_id = pool_fb ? pool_fb->last_vsync_id : 0;

	frame_id = render_info->cur_frame_id > 0 ?
			render_info->cur_frame_id : last_vsync_id;

	frame_rescue_trace("half: pid=%d frame_id=%lld cur_frame=%lld last_v_id=%llu\n",
		render_info->pid, frame_id, render_info->cur_frame_id, last_vsync_id);

	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (!frame_info || frame_id < 0
			|| sbe_is_frameid_less_than_recorded(render_info->pid, frame_id)) {
		frame_rescue_trace("half: frame_info not found for pid=%d frame_id=%llu\n",
				render_info->pid, frame_id);
		return -EINVAL;
	}

	// /* Read frame state from frame_info */
	frame_step = frame_info->cur_frame_step;

	if (is_running_rescue_enable
			&& frame_step <= FRAME_STEP_VSYNC_FOR_SBE_TO_APP_VSYNC)
		rescue_type = RESCUE_TYPE_WAITING_VSYNC;
	else if (frame_step > FRAME_STEP_VSYNC_FOR_SBE_TO_APP_VSYNC
			&& frame_step < FRAME_STEP_DO_FRAME_TRAVERSAL)
		rescue_type = RESCUE_TYPE_WAITING_ANIMATION_END;
	else if (is_traversal_heavy_enable
			&& frame_step == FRAME_STEP_DO_FRAME_TRAVERSAL)
		rescue_type = RESCUE_TYPE_TRAVERSAL_HEAVY;
	else if ((frame_info->frame_source == FRAME_SOURCE_SINGLE_RENDER_DISPATCH
				|| frame_info->frame_source == FRAME_SOURCE_SINGLE_RENDER_DRAWFRAME)
			&& frame_step >= FRAME_STEP_DRAW_FRAME_START
			&& frame_step < FRAME_STEP_DRAW_FRAME_QUEUE_START) {
		rescue_type = RESCUE_TYPE_DRAW_FRAME;
		rescue_mode = SBE_RESCUE_MODE_START;
	}
	//RESCUE_TYPE_TRAVERSAL_DYNAMIC -> one vsync timer goto 70%

	frame_rescue_trace("half: pid=%d frame_id=%lld step=%d rescue_type=%d\n",
		render_info->pid, frame_id, frame_step, rescue_type);

	/* Check if this is a heavy frame (for dynamic checkpoint adjustment) */
	if (dynamic_checkpoint_enable && render_info->frame_boost &&
			frame_info->start_ts > 0 && frame_step >= FRAME_STEP_DO_FRAME_TRAVERSAL) {
		unsigned long long start_to_traversal = frame_info->frame_start_to_traversal_time;

		/* Use pre-calculated threshold to avoid repeated division */
		if (render_info->frame_boost->heavy_frame_threshold_ns > 0) {
			if (start_to_traversal > render_info->frame_boost->heavy_frame_threshold_ns) {
				is_heavy_frame = 1;
				frame_rescue_trace("half: HEAVY FRAME detected pid=%d frame_id=%lld time=%llu\n",
					render_info->pid, frame_id, start_to_traversal);
			}
		}
	}

	if (rescue_type > 0) {
		unsigned long long rescue_target = render_info->target_time;

		if (delay > 0 && delay <= render_info->target_time)
			rescue_target = render_info->target_time - delay;

		sbe_do_rescue_timeout(render_info, rescue_mode, 0, rescue_type, rescue_target, frame_id);

		/* Track half rescue statistics for dynamic adjustment */
		if (dynamic_checkpoint_enable && render_info->frame_boost) {
			render_info->frame_boost->current_scroll_half_rescue_count++;
			if (is_heavy_frame)
				render_info->frame_boost->current_scroll_heavy_frame_count++;

			frame_rescue_trace("half: stats updated - half_rescue=%d heavy=%d\n",
				render_info->frame_boost->current_scroll_half_rescue_count,
				render_info->frame_boost->current_scroll_heavy_frame_count);
		}
	}

	return 0;
}

/**
 * sbe_frame_rescue_one_check - One VSync rescue check logic
 * @render_info: Pointer to render info structure
 *
 * Core logic for one VSync rescue decision making.
 * This function contains the main rescue decision logic.
 *
 * Return: 0 on success, negative error code on failure
 */
static int sbe_frame_rescue_one_check(struct sbe_render_info *render_info,
		unsigned long long delay)
{
	int rescue_type = 0;
	int rescue_mode = 0;
	int frame_step;
	struct hwui_frame_info *frame_info;
	long long frame_id;
	struct sbe_frame_boost *pool_fb;
	unsigned long long last_vsync_id;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return -EINVAL;

	/* Get current frame_id and find corresponding frame_info */
	pool_fb = query_frame_boost_from_pool(
			render_info->timer_pool_index, render_info->pid, render_info->buffer_id);
	last_vsync_id = pool_fb ? pool_fb->last_vsync_id : 0;

	frame_id = render_info->cur_frame_id > 0 ?
			render_info->cur_frame_id : last_vsync_id;

	frame_rescue_trace("one: pid=%d frame_id=%lld cur_frame=%lld last_v_id=%llu\n",
		render_info->pid, frame_id, render_info->cur_frame_id, last_vsync_id);

	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (!frame_info  || frame_id < 0
			|| sbe_is_frameid_less_than_recorded(render_info->pid, frame_id)) {
		frame_rescue_trace("one: frame_info not found or not in use for pid=%d frame_id=%lld\n",
				render_info->pid, frame_id);
		return -EINVAL;
	}

	frame_step = frame_info->cur_frame_step;

	if (render_info->sbe_rescue) {
		if (is_second_rescue_enable && frame_step < FRAME_STEP_DRAW_FRAME_QUEUE_START)
			sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_START, 0,
					RESCUE_TYPE_MAX_ENHANCE | RESCUE_TYPE_SECOND_RESCUE, 0, frame_id);

		if (is_continue_rescue_enable && pool_fb) {
			pool_fb->rescue_next_frame = 1;
			frame_rescue_trace("one: already rescue %d\n",
					pool_fb->rescue_next_frame);
		}
		return 0;
	}

	//hwui case --> frame_info->frame_source == FRAME_SOURCE_HWUI
	//webview case only rescue inner frame
	if (is_running_rescue_enable
			&& frame_step < FRAME_STEP_DRAW_FRAME_START) {
		rescue_type = RESCUE_TYPE_TRAVERSAL_OVER_VSYNC;
		rescue_mode = SBE_RESCUE_MODE_START;
	} else if (frame_info->frame_source == FRAME_SOURCE_HWUI
			&& frame_step >= FRAME_STEP_DRAW_FRAME_START
			&& frame_step < FRAME_STEP_DRAW_FRAME_QUEUE_START) {
		rescue_type = RESCUE_TYPE_DRAW_FRAME;
		rescue_mode = SBE_RESCUE_MODE_START;
	} else if ((frame_info->frame_source == FRAME_SOURCE_SINGLE_RENDER_DISPATCH
				|| frame_info->frame_source == FRAME_SOURCE_SINGLE_RENDER_DRAWFRAME)
			&& frame_step >= FRAME_STEP_DRAW_FRAME_START
			&& frame_step < FRAME_STEP_DRAW_FRAME_QUEUE_START) {
		//incase half do not rescue, because of timer too close
		rescue_type = RESCUE_TYPE_DRAW_FRAME;
		rescue_mode = SBE_RESCUE_MODE_START;
		//rescue to next frame?
	}

	frame_rescue_trace("one: pid=%d frame_id=%lld step=%d rescue_type=%d\n",
			render_info->pid, frame_id, frame_step, rescue_type);
	if (rescue_type > 0) {
		unsigned long long rescue_target = render_info->target_time;

		if (delay > 0 && delay <= render_info->target_time)
			rescue_target = render_info->target_time - delay;

		sbe_do_rescue_timeout(render_info, rescue_mode, 0, rescue_type, rescue_target, frame_id);
	}

	return 0;
}

/**
 * sbe_record_rescue_type - Record rescue_type for a given PID
 * @pid: Process ID
 * @rescue_type: Rescue type flags to record
 *
 * Records the rescue_type in a global array using PID as index.
 * Format: high 14 bits = PID % 16384, low 18 bits = rescue_type
 */
static void sbe_record_rescue_type(int pid, int rescue_type)
{
	int pid_mod = pid & 0x3FFF;  /* Use bitwise AND instead of modulo (equivalent to % 16384) */
	int record_value;
	int idx;
	int i;
	int found = 0;
	int stored_record;

	/* Construct record value: high 14 bits = PID mod, low 18 bits = rescue_type */
	record_value = ((pid_mod & 0x3FFF) << PID_SHIFT) | (rescue_type & RESCUE_TYPE_MASK);

	/* First, try to find existing record for this PID (lock-free read) */
	for (i = 0; i < RESCUE_TYPE_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(rescue_type_records[i]);
		if (((stored_record >> PID_SHIFT) & 0x3FFF) == pid_mod) {
			WRITE_ONCE(rescue_type_records[i], record_value);
			found = 1;
			frame_rescue_trace("record_rescue_type: update pid=%d (mod=%d) type=0x%x at idx=%d",
					pid, pid_mod, rescue_type, i);
			break;
		}
	}

	/* If not found, use round-robin index (atomic increment) */
	if (!found) {
		idx = atomic_read(&rescue_type_record_idx);
		WRITE_ONCE(rescue_type_records[idx], record_value);
		/* Atomic increment with wrap-around using if instead of modulo */
		idx++;
		if (idx >= RESCUE_TYPE_RECORD_SIZE)
			idx = 0;
		atomic_set(&rescue_type_record_idx, idx);
		frame_rescue_trace("record_rescue_type: new pid=%d (mod=%d) type=0x%x at idx=%d",
				pid, pid_mod, rescue_type, idx);
	}
}

/**
 * sbe_query_rescue_type - Query rescue_type for a given PID
 * @pid: Process ID to query
 *
 * Queries the recorded rescue_type for the given PID.
 *
 * Return: rescue_type if found, 0 if not found
 */
static int sbe_query_rescue_type(int pid)
{
	int pid_mod = pid & 0x3FFF;  /* Use bitwise AND instead of modulo (equivalent to % 16384) */
	int rescue_type = 0;
	int i;
	int stored_record;

	/* Search for matching PID (lock-free read) */
	for (i = 0; i < RESCUE_TYPE_RECORD_SIZE; i++) {
		stored_record = READ_ONCE(rescue_type_records[i]);
		if (((stored_record >> PID_SHIFT) & 0x3FFF) == pid_mod) {
			rescue_type = stored_record & RESCUE_TYPE_MASK;
			break;
		}
	}

	return rescue_type;
}

/**
* update_sbe_dy_rescue - Update dynamic rescue information
 * @thr: Render thread info
 * @sbe_dy_enhance: Dynamic enhance value
 * @rescue_type: Rescue type flags
 * @rescue_target: Target rescue time in nanoseconds
 * @frame_id: Frame identifier
 *
 * Updates rescue timing information and target time based on rescue type.
 * Handles pre-animation cases and dynamic rescue scenarios differently.
 */
static void update_sbe_dy_rescue(struct sbe_render_info *thr, int sbe_dy_enhance,
		int rescue_type, unsigned long long rescue_target, unsigned long long frame_id)
{
	unsigned long long ts = 0;

	if (frame_rescue_enable) {
		if ((rescue_type & RESCUE_TYPE_RUNNING) != 0
				|| (rescue_type & RESCUE_TYPE_WAITING_VSYNC) != 0) {
			ts = sbe_get_time();
			thr->rescue_start_time = ts;
		}
	}

	if ((rescue_type & RESCUE_TYPE_COUNTINUE_RESCUE) != 0
			&& ((rescue_type & RESCUE_TYPE_PRE_ANIMATION) != 0
			|| (rescue_type & RESCUE_TYPE_RUNNING) != 0)
			&& thr->rescue_start_time > 0) {
		//pre-animation case, think frame start time same as rescue time
		struct hwui_frame_info *frame = get_hwui_frame_info_by_frameid(thr, frame_id);

		if (frame) {
			update_hwui_frame_info(thr, frame, frame_id,
					0, 0, thr->rescue_start_time, 0, 0);
			//update rescue start time
			frame->start_ts = thr->rescue_start_time;
			frame->enhance = sbe_dy_enhance;
			frame->perf_idx = thr->smart_cap_uclamp_set > 0
					? thr->frame_sampling_cap : thr->ux_blc_cur;
		}

	} else if (((rescue_type & RESCUE_TYPE_WAITING_ANIMATION_END) != 0
			|| (rescue_type & RESCUE_TYPE_TRAVERSAL_DYNAMIC) != 0
			|| (rescue_type & RESCUE_TYPE_OI) != 0
			|| (rescue_type & RESCUE_TYPE_PRE_ANIMATION) != 0)
			&& (rescue_type & RESCUE_TYPE_COUNTINUE_RESCUE) == 0) {
		unsigned long long target_time = 0;
		struct hwui_frame_info *frame = get_hwui_frame_info_by_frameid(thr, frame_id);

		//update rescue start time
		ts = sbe_get_time();
		if (frame) {
			update_hwui_frame_info(thr, frame, frame_id, 0, 0, ts, 0, 0);
			frame->enhance = sbe_dy_enhance;
			frame->perf_idx = thr->smart_cap_uclamp_set > 0
					? thr->frame_sampling_cap : thr->ux_blc_cur;
		}

		sbe_trace("[SBE] %s %d dy_rescue id %lld sbe_dy_e:%d final_e %d rescue_t:%llu ts:%llu",
			__func__, thr->pid, frame_id, thr->sbe_dy_enhance_f,
			sbe_dy_enhance, rescue_target, ts);

		target_time = thr->target_time;

		if (target_time > 0) {
			//update rescue_target, default is 1/2 target_time
			if (rescue_target > 0 && rescue_target < target_time) {
				if(thr->sbe_rescue_target_time != rescue_target)
					thr->sbe_rescue_target_time = rescue_target;
			} else
				thr->sbe_rescue_target_time = (target_time >> 1);
		}

		thr->rescue_start_time = ts;

	}
	sbe_systrace_c(thr->pid, thr->buffer_id, rescue_type, "[ux]rescue_type");
}

/**
 * sbe_do_rescue_timeout - Perform rescue action and manage timeout guard
 * @thr: Render thread info
 * @start: SBE_RESCUE_MODE_START or SBE_RESCUE_MODE_END
 * @enhance: Implementation-defined enhance value (pass-through to sbe_do_rescue)
 * @rescue_type: Rescue flags (RESCUE_TYPE_*)
 * @rescue_target: Optional target time for the rescue (ns), 0 if not used
 * @frame_id: Frame identifier associated with this action
 *
 * Invokes sbe_do_rescue() and manages the timeout hrtimer that stops lingering
 * rescues. For START it cancels any previous timeout and starts a new one; for
 * END it cancels the timeout. Some operations are gated by feature switches.
 */
void sbe_do_rescue_timeout(struct sbe_render_info *thr, int start, int enhance,
		int rescue_type, unsigned long long rescue_target, unsigned long long frame_id)
{
	if (!thr)
		return;

	//for lagency sbe rescue
	if(!frame_rescue_enable) {
		sbe_do_rescue(thr, start, enhance, rescue_type, rescue_target, frame_id);
		if (start == SBE_RESCUE_MODE_START)
			/* update dynamic rescue information after rescue */
			update_sbe_dy_rescue(thr, thr->sbe_enhance, rescue_type, rescue_target, frame_id);
		return;
	}

	if (!is_running_rescue_enable && (rescue_type & RESCUE_TYPE_RUNNING) != 0){
		frame_rescue_trace("pid=%d, frame_id=%llu, skip running because of disabled.",
				thr->pid, frame_id);
		return;
	}

	if (sbe_frame_rescue_ensure_frame_boost(thr)) {
		frame_rescue_trace("do not rescue, boost failed. id=%llu", frame_id);
		return;
	}

	frame_rescue_trace("frame_rescue start=%d, pid=%d, frame_id=%llu, type=%d enhance=%d.",
					start, thr->pid, frame_id, rescue_type, enhance);

	/* Cancel buffer_filter timer when any rescue starts or ends */
	if (start == SBE_RESCUE_MODE_START || start == SBE_RESCUE_MODE_END)
		sbe_frame_rescue_cancel_buffer_filter(thr);

	if (is_margin_enable)
		rescue_type |= RESCUE_TYPE_ENABLE_MARGIN;

	/* Record rescue_type when starting rescue */
	if (start == SBE_RESCUE_MODE_START && rescue_type != 0) {
		if (rescue_type == RESCUE_TYPE_COUNTINUE_RESCUE
				&& (thr->sbe_rescue_type & RESCUE_TYPE_RUNNING) == 0
				&& (thr->sbe_rescue_type & RESCUE_TYPE_WAITING_VSYNC) == 0)
			thr->sbe_rescue_type = rescue_type;
		else
			thr->sbe_rescue_type |= rescue_type;
		sbe_record_rescue_type(thr->pid, thr->sbe_rescue_type);
	} else if (start == SBE_RESCUE_MODE_END) {
		thr->sbe_rescue_type = 0;
		sbe_record_rescue_type(thr->pid, 0);
	}

	if (start == SBE_RESCUE_MODE_START
			&& sbe_frame_rescue_filter(thr, rescue_type, frame_id)) {
		frame_rescue_trace("do not rescue, because of buffer filter");
		return;
	}

	/* do rescue action */
	sbe_do_rescue(thr, start, enhance, rescue_type, rescue_target, frame_id);

	if (start == SBE_RESCUE_MODE_START)
		/* update dynamic rescue information after rescue */
		update_sbe_dy_rescue(thr, thr->sbe_enhance, rescue_type, rescue_target, frame_id);

	/* timeout management:
	 * - for START: cancel previous and start a new timeout timer (rescue_timeout ms)
	 * - for END: cancel any pending timeout timer
	 */
	if (thr->frame_boost) {
		struct sbe_frame_boost *pool_fb;

		sbe_frame_rescue_cancel_timeout(thr);

		/* Get pool object for update_frame_id operations */
		pool_fb = query_frame_boost_from_pool(thr->timer_pool_index,
				thr->pid, thr->buffer_id);

		if ((rescue_type & RESCUE_TYPE_RUNNING) != 0 && pool_fb)
			pool_fb->update_frame_id = 1;

		if (start == SBE_RESCUE_MODE_START) {
			unsigned long long rescue_timeout_tmp = rescue_timeout;

			/* 2. start new timeout work with val rescue_timeout(ms) */
			if (rescue_timeout_tmp <= 10000 && pool_fb) {
				unsigned long long timeOutDur = rescue_timeout_tmp * 1000000;

				if (timeOutDur < thr->target_time_ns)
					timeOutDur = 2 * thr->target_time_ns;

				/* Sync parameters to pool object (single source of truth) */
				pool_fb->rescue_timeout_active = 1;
				pool_fb->rescue_timeout_gen++;

				/* Start timer using pool object */
				hrtimer_start(&pool_fb->rescue_timeout_timer, ns_to_ktime(timeOutDur),
					HRTIMER_MODE_REL);

				frame_rescue_trace("start_timeout: pid=%d frame_id=%llu dur=%dms",
					thr->pid, frame_id, rescue_timeout);
			}
		}
	}
}

/**
 * sbe_frame_rescue_cancel - Cancel active rescue timers
 * @render_info: Pointer to render info structure
 *
 * Cancels any active rescue timers for the given render info.
 */
void sbe_frame_rescue_cancel(struct sbe_render_info *render_info, int clear)
{
	if (!render_info)
		return;

	sbe_cancel_pool_timers_by_owner(render_info);
	render_info->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;

	if (clear) {
		if (render_info->frame_boost) {
			kmem_cache_free(sbe_frame_boost_cachep, render_info->frame_boost);
			render_info->frame_boost = NULL;
		}
	}
}

/**
 * sbe_frame_rescue_update_frame_info - Update frame information
 * @render_info: Pointer to render info structure
 * @rescue_mode: Rescue mode (SBE_RESCUE_MODE_NOTIFY_FRAME_INFO for frame info update)
 * @frame_step: Current frame step (passed via enhance parameter)
 * @rescue_type: Rescue type flags (contains SBE_NOTIFY_TYPE encoded state)
 * @frame_interval_ns: Frame interval in nanoseconds
 * @rescue_target_time_ns: Target rescue time in nanoseconds
 *
 * Updates the frame information structure with latest state from userspace.
 * NEW: rescue_mode (SBE_RESCUE_MODE_NOTIFY_FRAME_INFO) identifies frame info update
 * NEW: frame_step is passed via enhance parameter
 * NEW: State flags are decoded from rescue_type using SBE_NOTIFY_TYPE definitions
 *
 * Return: 0 on success, negative error code on failure
 */
int sbe_frame_rescue_update_frame_info(struct sbe_render_info *render_info,
				int rescue_mode, int frame_step, int rescue_type,
				unsigned long long frame_interval_ns,
				unsigned long long rescue_target_time_ns)
{
	struct hwui_frame_info *frame_info;
	unsigned long long frame_id;
	struct sbe_frame_boost *pool_fb;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return -EINVAL;

	/* Check if this is a NOTIFY_FRAME_INFO call */
	if (rescue_mode != SBE_RESUCE_MODE_NOTIFY_FRAME_INFO) {
		/* This is a regular rescue call, not frame info update */
		return 0;
	}

	/* Get current frame_id from pool object */
	pool_fb = query_frame_boost_from_pool(
			render_info->timer_pool_index, render_info->pid, render_info->buffer_id);
	frame_id = pool_fb ? pool_fb->last_vsync_id : 0;

	/* Get or allocate frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (!frame_info) {
		frame_rescue_trace("update_frame_info: failed to get frame_info for frame_id=%llu\n",
				frame_id);
		return -ENOMEM;
	}

	frame_rescue_trace("update_frame_info: pid=%d step=%d strength=%d running=%d id=%d\n",
			render_info->pid, frame_info->cur_frame_step, frame_info->frame_status, frame_id);

	return 0;
}

/**
 * sbe_frame_rescue_on_frame_err - Handle frame error event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that encountered error
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when a frame error occurs. This function processes the error
 * and may cancel ongoing rescue operations for the affected frame.
 */
void sbe_frame_rescue_on_frame_err(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long frame_err_time,
				long long frame_flags)
{
	struct hwui_frame_info *frame_info;
	struct sbe_frame_boost *pool_fb;

	if (frame_rescue_alloc_fail || !render_info)
		return;

	/* Get frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (frame_info) {
		int frame_status = (frame_flags & FRAME_MASK) >> 16;

		/* Update frame step to indicate error state */
		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_DRAW_FRAME_END);
		frame_info->dur_ts = 0;
		frame_info->has_next_frame =
			((frame_status & FRAME_STATUS_HAS_NEXT_FRAME) != 0);
		frame_rescue_trace("on_frame_err: pid=%d frame_id=%llu flags=0x%llx next=%d\n",
				render_info->pid, frame_id, frame_flags,
				frame_info->has_next_frame);
	}

	if (!frame_rescue_enable)
		return;

	frame_rescue_trace("on_frame_err: pid=%d frame_id=%llu\n",
			render_info->pid, frame_id);

	if (render_info->cur_frame_id == frame_id) {
		/* Cancel any active rescue for this frame if it's current or newer */
		frame_rescue_trace("on_frame_err: cancelled rescue for pid=%d frame_id=%llu\n",
				render_info->pid, frame_id);
			sbe_frame_rescue_cancel_rescue(render_info);
			render_info->cur_frame_id = -1;
	}

	pool_fb = query_frame_boost_from_pool(
			render_info->timer_pool_index, render_info->pid, render_info->buffer_id);

	if (pool_fb && pool_fb->buffer_filter_active) {
		frame_rescue_trace("on_frame_err: cancel buffer_filter timer for frame_id=%llu\n",
				frame_id);
			sbe_frame_rescue_cancel_buffer_filter(render_info);
		}

	/* Check has_next_frame: if next frame was requested and a vsync arrived
	 * during this error frame (between frame_start and frame_err_time),
	 * start rescue timers for the upcoming frame so it doesn't miss
	 * its rescue window.
	 */
	if (frame_info && frame_info->has_next_frame
			&& render_info->frame_boost && pool_fb
			&& pool_fb->last_vsync_ts > frame_info->start_ts
			&& pool_fb->last_vsync_ts < frame_err_time) {
		long long timer_offset = sbe_get_time() - pool_fb->last_vsync_ts;

		render_info->cur_frame_id = frame_id + 1;

		if (timer_offset > 0 && render_info->target_fps > 0) {
			sbe_frame_rescue_start_timers(render_info,
					render_info->cur_frame_id,
					timer_offset, render_info->target_fps, 1);
		}

		frame_rescue_trace(
			"on_frame_err: has_next_frame pid=%d f_id=%llu next=%llu offset=%lld\n",
			render_info->pid, frame_id,
			render_info->cur_frame_id, timer_offset);

		render_info->cur_frame_id = -1;
	}

	render_info->last_frame_id = frame_id;
}

/**
 * sbe_frame_rescue_on_frame_start - Handle frame start event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is starting
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when a frame starts. This function may initialize rescue
 * tracking for the new frame.
 */
void sbe_frame_rescue_on_frame_start(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags)
{
	struct hwui_frame_info *frame_info;
	struct sbe_frame_boost *pool_fb;

	if (!render_info)
		return;

	frame_rescue_trace("on_frame_start: pid=%d frame_id=%llu\n",
				render_info->pid, frame_id);

	/* Get or allocate frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	/* Try to get a valid frame from pool if not found */
	if (!frame_info)
		frame_info = get_valid_hwui_frame_info_from_pool(render_info);

	if (frame_info) {
		unsigned long long rescue_start_time = 0;

		if (frame_rescue_enable && ((render_info->sbe_rescue_type & RESCUE_TYPE_RUNNING) != 0
				|| (render_info->sbe_rescue_type & RESCUE_TYPE_WAITING_VSYNC) != 0)
				&& render_info->rescue_start_time > 0) {
			if (ts > render_info->rescue_start_time)
				frame_info->running_rescue_dur = ts - render_info->rescue_start_time;
			else
				frame_info->running_rescue_dur = 0;
			rescue_start_time = render_info->rescue_start_time;
		}

		/* Update frame step to indicate frame has started */
		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_VSYNC_FOR_APP_TO_TRAVERSAL);
		frame_info->frameID = frame_id;
		frame_info->frame_source = FRAME_SOURCE_HWUI;
		frame_info->is_prefetcher_frame = ((frame_flags & FRAME_STATUS_PREFETCHER_FRAME) != 0);
		frame_info->frame_status =
			(frame_flags & FRAME_MASK) >> 16 & (FRAME_STATUS_INPUT | FRAME_STATUS_FLING);
		update_hwui_frame_info(render_info, frame_info, frame_id, ts,
				0, rescue_start_time, 0, 0);
	}

	if (!frame_rescue_enable  || frame_rescue_alloc_fail)
		return;

	pool_fb = query_frame_boost_from_pool(
				render_info->timer_pool_index, render_info->pid, render_info->buffer_id);

	if(render_info->frame_boost && pool_fb) {
		frame_rescue_trace("on_frame_start: pid=%d cf_id=%llu of_id=%lld lf_id=%lld nf=%d uf=%d\n",
				render_info->pid, render_info->cur_frame_id, render_info->overlap_frame_id,
				render_info->last_frame_id, pool_fb->rescue_next_frame,
				pool_fb->update_frame_id);
		if (pool_fb->buffer_filter_active && pool_fb->buffer_filter_vsync_id == 0)
			pool_fb->buffer_filter_vsync_id = frame_id;
	}

	if (render_info->last_frame_id < render_info->cur_frame_id)
		render_info->overlap_frame_id = frame_id;//check it at frame end
	else {//new frame
		int rescue_type = 0;

		render_info->cur_frame_id = frame_id;

		if (pool_fb && pool_fb->vsync_boost_active) {
			pool_fb->half_work_vsync_id = frame_id;
			pool_fb->one_work_vsync_id = frame_id;
		}

		//update rescue frame id for running rescue
		if (render_info->sbe_rescue && pool_fb
				&& pool_fb->update_frame_id) {
			pool_fb->update_frame_id = 0;
			rescue_type = RESCUE_TYPE_COUNTINUE_RESCUE;
			frame_rescue_trace("on_frame_start: pid=%d frame_id=%llu rescue update frame id,\n",
				render_info->pid, frame_id);
		}

		if (!rescue_type && pool_fb
				&& pool_fb->rescue_next_frame) {
			pool_fb->rescue_next_frame = 0;
			rescue_type = RESCUE_TYPE_COUNTINUE_RESCUE;
			frame_rescue_trace("on_frame_start: pid=%d frame_id=%llu rescue next frame,\n",
				render_info->pid, frame_id);
		}

		if (rescue_type > 0)
			sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_START, 0,
				rescue_type, render_info->target_time, frame_id);

		/* Prefetcher frame: previous frame cancelled timers, start one timer
		 * with offset from last VSync to cover remaining frame budget.
		 */
		if (frame_info && frame_info->is_prefetcher_frame
				&& pool_fb && !pool_fb->vsync_boost_active
				&& !rescue_type && render_info->target_fps > 0
				&& pool_fb->last_vsync_ts > 0) {
			long long offset = ts - pool_fb->last_vsync_ts;

			if (offset < 0)
				offset = 0;
			sbe_frame_rescue_start_timers(render_info, frame_id,
					offset, render_info->target_fps, 1);
			frame_rescue_trace("on_frame_start: prefetcher pid=%d frame_id=%llu offset=%lld\n",
					render_info->pid, frame_id, offset);
		}

	}
	frame_rescue_trace("on_frame_start: pid=%d frame_id=%llu overlap_f=%lld cur_frame=%llu,\n",
			render_info->pid, frame_id, render_info->overlap_frame_id, render_info->cur_frame_id);
}

/**
 * sbe_frame_rescue_on_frame_end - Handle frame end event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is ending
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when a frame ends. This function may stop rescue operations
 * and clean up resources for the completed frame.
 */
void sbe_frame_rescue_on_frame_end(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long frame_end_time, long long frame_flags)
{
	struct hwui_frame_info *frame_info;
	struct sbe_frame_boost *pool_fb;
	unsigned long long frame_dur = 0;
	int prefetch_frame = 0;

	if (!render_info)
		return;

	/* Get frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	/* Update frame step to indicate frame has ended */
	if (frame_info) {
		int frame_status = (frame_flags & FRAME_MASK) >> 16;

		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_DRAW_FRAME_END);
		frame_rescue_trace("on_frame_end: pid=%d frame_id=%llu step=%d\n",
				render_info->pid, frame_id, frame_info->cur_frame_step);
		frame_info->end_ts = frame_end_time;
		frame_info->end_buffer_count = render_info->cur_buffer_count;
		if (frame_end_time > frame_info->start_ts)
			frame_dur = frame_end_time - frame_info->start_ts;
		else
			frame_dur = 0;
		frame_info->dur_ts = frame_dur;
		if (render_info->frame_boost)
			render_info->frame_boost->frame_count++;
		prefetch_frame = frame_info->is_prefetcher_frame;
		frame_info->has_next_frame =
			((frame_status & FRAME_STATUS_HAS_NEXT_FRAME) != 0);
	}

	if (!frame_rescue_enable) {
		//stop this frame id rescue if it is ongoing
		if (render_info->sbe_rescuing_frame_id <= frame_id
				&& render_info->sbe_rescue != 0)
			sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_END, 0, 0, 0, frame_id);
		return;
	}

	frame_rescue_trace("on_frame_end: pid=%d frame_id=%llu pre_frame=%d rescue_f=%d rescue=%d\n",
				render_info->pid, frame_id, prefetch_frame,
				render_info->sbe_rescuing_frame_id, render_info->sbe_rescue);

	/* Requirement 2: Cancel buffer_filter timer when the corresponding frame ends */
	pool_fb = query_frame_boost_from_pool(
			render_info->timer_pool_index, render_info->pid, render_info->buffer_id);

	if (pool_fb && pool_fb->buffer_filter_active) {
		if ((pool_fb->buffer_filter_rescue_type & RESCUE_TYPE_RUNNING)
				&& render_info->sbe_rescue) {
			frame_rescue_trace("on_frame_end: skip cancel buffer_filter, running rescue active");
		} else {
			frame_rescue_trace("on_frame_end: cancel buffer_filter timer for frame_id=%llu\n",
					frame_id);
			sbe_frame_rescue_cancel_buffer_filter(render_info);
		}
	}

	/* Stop this frame's rescue if it is ongoing.
	 * For prefetcher frames: only continue rescue if frame_dur > 1/2 vsync
	 * (heavy prefetch frame needs sustained boost), otherwise end rescue.
	 */
	if (render_info->sbe_rescuing_frame_id <= frame_id
			&& render_info->sbe_rescue != 0) {
		if (!prefetch_frame
				|| frame_dur <= (render_info->target_time_ns >> 1))
			sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_END,
					0, 0, 0, frame_id);
	}

	/* Cancel any active rescue check for this frame if it's current or newer.
	 * For prefetcher frames: cancel timers if frame_dur <= 1/2 vsync
	 * (light prefetch, no need for continued rescue protection).
	 */
	if (frame_id >= render_info->cur_frame_id
			&& (!prefetch_frame
				|| frame_dur <= (render_info->target_time_ns >> 1)))
		sbe_frame_rescue_cancel_rescue(render_info);

	render_info->last_frame_id = frame_id;
	render_info->last_frame_end_time = frame_end_time;

	if(render_info->frame_boost && pool_fb)
		frame_rescue_trace("on_frame_end: pid=%d f_id=%llu of_id=%lld lf_id=%lld nf=%d uf=%d\n",
				render_info->pid, frame_id, render_info->overlap_frame_id,
				render_info->last_frame_id, pool_fb->rescue_next_frame,
				pool_fb->update_frame_id);

	//frame end but there has NORMAL overlap frame
	if (render_info->frame_boost && render_info->overlap_frame_id > frame_id
				&& render_info->overlap_frame_id > render_info->last_frame_id) {
		int rescue_type = 0;
		long long timer_offset = pool_fb ? (sbe_get_time() - pool_fb->last_vsync_ts) : 0;

		render_info->cur_frame_id = render_info->overlap_frame_id;

		/* Sync IDs to cur_frame_id so in-flight works validate correctly. */
		if (pool_fb) {
			pool_fb->half_work_vsync_id = render_info->cur_frame_id;
			pool_fb->one_work_vsync_id = render_info->cur_frame_id;
		}

		//update rescue frame id for running rescue
		if (render_info->sbe_rescue && pool_fb
				&& pool_fb->update_frame_id) {
			pool_fb->update_frame_id = 0;
			rescue_type = RESCUE_TYPE_COUNTINUE_RESCUE;
			frame_rescue_trace("on_frame_end: pid=%d frame_id=%llu rescue update frame id,\n",
				render_info->pid, frame_id);
		}

		if (pool_fb && pool_fb->rescue_next_frame) {
			pool_fb->rescue_next_frame = 0;
			rescue_type = RESCUE_TYPE_COUNTINUE_RESCUE;
			frame_rescue_trace("on_frame_end: pid=%d frame_id=%llu rescue next frame,\n",
				render_info->pid, frame_id);
		}

		if (rescue_type > 0) {
			sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_START, 0,
				rescue_type, render_info->target_time, render_info->cur_frame_id);
		} else if (timer_offset > 0) {
			sbe_frame_rescue_start_timers(render_info, render_info->cur_frame_id,
				timer_offset, render_info->target_fps, 0);
		}
		// else ---> new vsync start, do not  send timer for this frame
	} else if (frame_info && frame_info->has_next_frame
				&& render_info->frame_boost && pool_fb
				&& pool_fb->last_vsync_ts > frame_info->start_ts
				&& pool_fb->last_vsync_ts < frame_end_time) {
		/* Next frame was requested and a vsync arrived during this frame
		 * (between frame_start and frame_end), but the next doFrame hasn't
		 * started because running tasks blocked it. Start timers so rescue
		 * is not missed for the upcoming frame.
		 */
		long long timer_offset = sbe_get_time() - pool_fb->last_vsync_ts;

		/* Temporarily set cur_frame_id so start_timers saves
		 * the correct vsync_id into half/one_work_vsync_id.
		 * Reset to -1 afterwards to avoid false overlap detection
		 * when the real next frame begins.
		 */
		render_info->cur_frame_id = frame_id + 1;

		if (timer_offset > 0 && render_info->target_fps > 0) {
			sbe_frame_rescue_start_timers(render_info,
					render_info->cur_frame_id,
					timer_offset, render_info->target_fps, 1);
		}

		frame_rescue_trace(
			"on_frame_end: has_next_frame pid=%d f_id=%llu next=%llu offset=%lld\n",
			render_info->pid, frame_id,
			render_info->cur_frame_id, timer_offset);

		render_info->cur_frame_id = -1;
	} else /* overlap already end, maybe frame err case*/
		render_info->cur_frame_id = -1;

	frame_rescue_trace("on_frame_end: pid=%d frame_id=%llu cur_frame_id=%lld\n",
				render_info->pid, frame_id, render_info->cur_frame_id);

	render_info->overlap_frame_id = -1;

	//check should disable buffer filter or not
	if (frame_dur > BUFFER_FILTER_DROP_120FPS_THRESHOLD && render_info->frame_boost
			&& (render_info->sbe_rescue_type & RESCUE_TYPE_TRAVERSAL_OVER_VSYNC) != 0
			&& !prefetch_frame)
		render_info->frame_boost->buffer_filter_lead_drop_count++;

}

/**
 * sbe_frame_rescue_on_doframe_end - Handle doFrame end event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID for the doFrame that ended
 * @frame_flags: Frame flags containing frame status information
 *
 * Called when doFrame processing ends. This function updates frame
 * step information and may trigger rescue decisions based on the
 * frame's progress through the rendering pipeline.
 */
void sbe_frame_rescue_on_doframe_end(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				long long frame_flags)
{
	struct hwui_frame_info *frame_info;
	int frame_status = (frame_flags & FRAME_MASK) >> 16;
	int rescue_type;
	unsigned long long rescue_time = 0;
	struct ux_scroll_info *scroll_info = NULL;

	if (!render_info)
		return;

	frame_rescue_trace("on_doframe_end: pid=%d frame_id=%llu\n",
			render_info->pid, frame_id);
	/* Get frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (frame_info) {
		/* Update frame step to indicate doFrame has ended */
		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_DO_FRAME_END);
		frame_rescue_trace("on_doframe_end: pid=%d frame_id=%llu flags=0x%llx step=%d\n",
				render_info->pid, frame_id, frame_flags, frame_info->cur_frame_step);

		rescue_type = render_info->sbe_rescue_type;

		frame_info->rescue_reason = rescue_type;
		if (rescue_type == RESCUE_TYPE_COUNTINUE_RESCUE)
			frame_info->count_rescue = 0;
		frame_info->frame_status |= frame_status;
		frame_info->has_next_frame = ((frame_status & FRAME_STATUS_HAS_NEXT_FRAME) != 0);
		//this frame meet buffer count filter
		if (!frame_info->rescue
				&& ((rescue_type & RESCUE_TYPE_WAITING_ANIMATION_END) != 0
				|| (rescue_type & RESCUE_TYPE_TRAVERSAL_DYNAMIC) != 0
				|| (rescue_type & RESCUE_TYPE_OI) != 0)
				&& frame_info->start_ts != 0 && render_info->target_time > 0) {
			//thinking rescue time is 1/2 vsync rescue
			rescue_time = frame_info->start_ts + (render_info->target_time >> 1);
			update_hwui_frame_info(render_info, frame_info, frame_id, 0, 0, rescue_time, 0, 0);
		}
		render_info->rescue_start_time = 0;

		scroll_info = get_latest_ux_scroll_info(render_info);

		if (!scroll_info)
			return;

		scroll_info->last_frame_ID = frame_id;
	}
	//check no draw case here -> already check in frame err
}

void sbe_frame_rescue_on_receive_frame_info(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				int frame_status, unsigned long long ts)
{
	struct hwui_frame_info *frame_info;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return;

	frame_rescue_trace("receive_frame_info: pid=%d frame_id=%llu\n",
			render_info->pid, frame_id);
	/* Get frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (frame_info) {
		if ((frame_status & FRAME_STATUS_TRAVERSAL_BEGIN) != 0) {
			sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_DO_FRAME_TRAVERSAL);
			if (ts > frame_info->start_ts)
				frame_info->frame_start_to_traversal_time = ts - frame_info->start_ts;
			else
				frame_info->frame_start_to_traversal_time = 0;
		}

		frame_rescue_trace("receive_frame_info: pid=%d frame_id=%llu status=0x%llx step=%d\n",
				render_info->pid, frame_id, frame_status, frame_info->cur_frame_step);
	}
}

/**
 * sbe_frame_rescue_check_vsync_start - Check for running rescue emergency pull
 * @render_info: Pointer to render info structure
 * @vsync_id: Current VSync ID
 *
 * Checks if running message has timed out and needs emergency pull.
 * This is called on VSync event before starting normal rescue timers.
 *
 * Return: 1 if emergency pull was executed (caller should return early),
 *         0 if no emergency pull needed (continue normal flow),
 *         negative error code on failure
 */
int sbe_frame_rescue_check_vsync_start(struct sbe_render_info *render_info, int owner_id,
					unsigned long long vsync_id, unsigned long long ts)
{
	struct hwui_frame_info *frame_info;
	struct sbe_frame_boost *pool_fb;
	unsigned long long diff_time = 0;
	unsigned long long dedup_window;

	frame_rescue_trace("vsync_start: vsync=%llu frame_rescue_enable=%d owner_id=%d ts=%llu",
			vsync_id, frame_rescue_enable, owner_id, ts);

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return -EINVAL;

	// do not support fps over 400hz
	if (render_info->target_fps > 400 || render_info->target_fps < 10)
		return -EINVAL;

	if (render_info->target_time_ns <=0 && render_info->target_fps > 0)
		render_info->target_time_ns = div_u64(1000000000, render_info->target_fps);

	//100ms for 120Hz this frame no draw, not start timer
	if(render_info->last_frame_end_time > 0
			&& (ts - render_info->last_frame_end_time) > 13 * render_info->target_time_ns)
		return -EINVAL;

	frame_info = get_valid_hwui_frame_info_from_pool(render_info);
	if (frame_info) {
		frame_info->frameID = vsync_id;
		frame_info->ownerId = owner_id;
		frame_info->pid = render_info->pid;
		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_VSYNC_FOR_SBE_TO_APP_VSYNC);
	}

	/* Ensure frame_boost is initialized */
	if (sbe_frame_rescue_ensure_frame_boost(render_info)) {
		frame_rescue_trace("vsync_start: failed to allocate frame_boost\n");
		return -EINVAL;
	}

	/* Get pool object to check last vsync timestamp */
	pool_fb = query_frame_boost_from_pool(render_info->timer_pool_index,
			render_info->pid, render_info->buffer_id);
	if (pool_fb) {
		diff_time = ts - pool_fb->last_vsync_ts;
		dedup_window = render_info->target_time_ns > 2000000 ?
				render_info->target_time_ns - 2000000 : 1000000;
		if (pool_fb->last_vsync_ts > 0 && diff_time < dedup_window) {
			frame_rescue_trace("vsync_start: same period %llu < %llu, skip\n",
					diff_time, dedup_window);
			return -EINVAL;
		}
	}

	if (pool_fb) {
		pool_fb->last_vsync_id = vsync_id;
		pool_fb->last_vsync_ts = ts;
	}

	/* Update heavy_frame_threshold_ns when target_time_ns changes */
	if (render_info->frame_boost->heavy_frame_threshold_ns <= 0)
		render_info->frame_boost->heavy_frame_threshold_ns =
				div_u64(render_info->target_time_ns * heavy_frame_threshold_percent, 100);

	// check prefetch frame rescue
	if (render_info->cur_frame_id > 0) {
		struct hwui_frame_info *cur_frame;

		cur_frame = get_hwui_frame_info_by_frameid(render_info, render_info->cur_frame_id);
		if (cur_frame && cur_frame->is_prefetcher_frame
				&& cur_frame->cur_frame_step < FRAME_STEP_DRAW_FRAME_END) {
			sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_START, 0,
					RESCUE_TYPE_RUNNING, render_info->target_time, render_info->cur_frame_id);
			frame_rescue_trace("vsync_start: prefetch frame rescue\n");
			return 1;
		}
	}

	/* Start rescue timers when no timer is active, covering two cases:
	 * Case 1: last frame already ended, waiting for new frame
	 * Case 2: VSync arrived late (after frame_begin due to scheduling),
	 *         the frame is already running but no timer was started.
	 *         Strict checks: frame_id must match vsync_id, no active rescue,
	 *         and elapsed time within one frame interval to avoid stale VSync.
	 */
	if (pool_fb && !pool_fb->vsync_boost_active
			&& (render_info->last_frame_id >= render_info->cur_frame_id
				|| (render_info->cur_frame_id > render_info->last_frame_id
					&& render_info->cur_frame_id == (long long)vsync_id
					&& !render_info->sbe_rescue
					&& (sbe_get_time() - ts) < render_info->target_time_ns))) {
		long long offset = 0;

		if (render_info->cur_frame_id > render_info->last_frame_id)
			offset = (long long)(sbe_get_time() - ts);
		if (offset < 0)
			offset = 0;

		sbe_frame_rescue_start_timers(render_info, vsync_id, offset,
				render_info->target_fps, 0);
	}

	frame_rescue_trace("vsync: timers started: pid=%d owner=%d vsync=%llu,last_f=%llu cur_f=%llu",
		render_info->pid, owner_id, vsync_id,
		render_info->last_frame_id, render_info->cur_frame_id);

	/* Return 1 to indicate emergency pull was executed */
	return 1;
}

/**
 * sbe_do_frame_rescue_half - Work handler for half-VSync rescue
 * @frame_boost: Pointer to the frame boost structure
 *
 * Runs in process context when the half-VSync timer fires. Validates the
 * saved vsync_id to drop stale work:
 * - If frame is running (cur_frame_id > 0): check saved == cur_frame_id
 * - If frame not running (cur_frame_id <= 0): check saved > last_frame_id
 *   (allows execution if frame hasn't started yet)
 *
 * Context: Process context. Takes and releases sbe_tree_lock.
 * Return: void
 */
/* Work handler for half vsync boost */
static void sbe_do_frame_rescue_half(struct sbe_frame_boost *frame_boost)
{
	struct sbe_render_info *render_info = NULL;
	unsigned long long saved_vsync_id;
	int pool_idx;

	if (!frame_boost) {
		frame_rescue_trace("half_work: frame_boost is NULL\n");
		return;
	}

	sbe_get_tree_lock(__func__);

	saved_vsync_id = frame_boost->half_work_vsync_id;

	pool_idx = frame_boost->timer_pool_index;

	/* Gen pairing check: reject stale work from previous timer arm */
	if (frame_boost->half_work_fired_gen != frame_boost->half_work_gen) {
		frame_rescue_trace("half_work: stale gen fired=%u cur=%u, skip\n",
				frame_boost->half_work_fired_gen, frame_boost->half_work_gen);
		sbe_put_tree_lock(__func__);
		return;
	}


	render_info = sbe_get_render_info(frame_boost->pid, frame_boost->bufferId, 0);
	if (!render_info) {
		frame_rescue_trace("half_work: render_info is NULL (pool_idx=%d)\n",
				pool_idx);
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	/* Verify this pool item still belongs to this render_info */
	if (pool_idx != render_info->timer_pool_index) {
		frame_rescue_trace("half_work: owner mismatch (pool_idx=%d)\n",
				pool_idx);
		render_info->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	/* Check if this work is still valid
	 * Two cases:
	 * 1. Frame is running (cur_frame_id > 0): check if saved matches cur_frame_id
	 * 2. Frame not running (cur_frame_id <= 0): check if frame already ended
	 *    - If saved <= last_frame_id: frame already ended, drop it
	 *    - If saved > last_frame_id: frame hasn't started yet, allow it
	 */
	if (render_info->cur_frame_id > 0) {
		if (saved_vsync_id != render_info->cur_frame_id) {
			frame_rescue_trace("half_work: stale work, saved=%llu != cur=%lld\n",
					saved_vsync_id, render_info->cur_frame_id);
			sbe_put_tree_lock(__func__);
			return;
		}
	} else {
		if (saved_vsync_id <= render_info->last_frame_id) {
			frame_rescue_trace("half_work: stale work, saved=%llu <= last=%lld (frame ended)\n",
					saved_vsync_id, render_info->last_frame_id);
			sbe_put_tree_lock(__func__);
			return;
		}
		/* else: saved > last_frame_id, frame hasn't started yet, allow execution */
	}

	/* Call frame rescue module for actual rescue logic */
	sbe_frame_rescue_half_check(render_info, frame_boost->half_check_delay);

	sbe_put_tree_lock(__func__);
}

/**
 * sbe_frame_rescue_timer_half_callback - Half-VSync hrtimer callback
 * @timer: The hrtimer instance for half-VSync
 *
 * Schedules the half-stage work for processing in process context.
 * Note: half_work_vsync_id is now assigned in on_frame_start when vsync_boost_active,
 * for consistency with buffer_filter_vsync_id handling.
 *
 * Return: HRTIMER_NORESTART
 */
static enum hrtimer_restart sbe_frame_rescue_timer_half_callback(struct hrtimer *timer)
{
	struct sbe_frame_boost *frame_boost;

	frame_boost = container_of(timer, struct sbe_frame_boost, vsync_boost_half);
	if (!frame_boost) {
		frame_rescue_trace("[FRAME_RESCUE] half_callback: frame_boost is NULL\n");
		return HRTIMER_NORESTART;
	}

	/* Capture gen for pairing validation in work handler */
	frame_boost->half_work_fired_gen = frame_boost->half_work_gen;

	/* Queue request for half vsync rescue */
	sbe_rescue_queue_request(frame_boost, SBE_RESCUE_REQ_HALF);

	return HRTIMER_NORESTART;
}

/**
 * sbe_do_frame_rescue_one - Work handler for one-VSync rescue
 * @frame_boost: Pointer to the frame boost structure
 *
 * Runs in process context when the one-VSync timer fires. Validates the
 * saved vsync_id to drop stale work:
 * - If frame is running (cur_frame_id > 0): check saved == cur_frame_id
 * - If frame not running (cur_frame_id <= 0): check saved > last_frame_id
 *   (allows execution if frame hasn't started yet)
 * Clears the vsync_boost_active flag when done.
 *
 * Context: Process context. Takes and releases sbe_tree_lock.
 * Return: void
 */
/* Work handler for one vsync boost */
static void sbe_do_frame_rescue_one(struct sbe_frame_boost *frame_boost)
{
	struct sbe_render_info *render_info = NULL;
	unsigned long long saved_vsync_id;
	int pool_idx;

	if (!frame_boost) {
		frame_rescue_trace("one_work: frame_boost is NULL\n");
		return;
	}

	sbe_get_tree_lock(__func__);

	/* Save the vsync_id that was captured when timer fired */
	saved_vsync_id = frame_boost->one_work_vsync_id;

	/* Get pool item to access owner and index */
	pool_idx = frame_boost->timer_pool_index;

	/* Gen pairing check: reject stale work from previous timer arm */
	if (frame_boost->one_work_fired_gen != frame_boost->one_work_gen) {
		frame_rescue_trace("one_work: stale gen fired=%u cur=%u, skip\n",
				frame_boost->one_work_fired_gen, frame_boost->one_work_gen);
		sbe_put_tree_lock(__func__);
		return;
	}

	render_info = sbe_get_render_info(frame_boost->pid, frame_boost->bufferId, 0);
	if (!render_info) {
		frame_rescue_trace("one_work: render_info is NULL (pool_idx=%d)\n",
				pool_idx);
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	/* Verify this pool item still belongs to this render_info */
	if (pool_idx != render_info->timer_pool_index) {
		frame_rescue_trace("one_work: owner mismatch (pool_idx=%d)\n",
				pool_idx);
		render_info->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	/* Check if this work is still valid
	 * Two cases:
	 * 1. Frame is running (cur_frame_id > 0): check if saved matches cur_frame_id
	 * 2. Frame not running (cur_frame_id <= 0): check if frame already ended
	 *    - If saved <= last_frame_id: frame already ended, drop it
	 *    - If saved > last_frame_id: frame hasn't started yet, allow it
	 */
	if (render_info->cur_frame_id > 0) {
		if (saved_vsync_id != render_info->cur_frame_id) {
			frame_rescue_trace("one_work: stale work, saved=%llu != cur=%lld\n",
					saved_vsync_id, render_info->cur_frame_id);
			sbe_put_tree_lock(__func__);
			return;
		}
	} else {
		if (saved_vsync_id <= render_info->last_frame_id) {
			frame_rescue_trace("one_work: stale work, saved=%llu <= last=%lld (frame ended)\n",
					saved_vsync_id, render_info->last_frame_id);
			sbe_put_tree_lock(__func__);
			return;
		}
		/* else: saved > last_frame_id, frame hasn't started yet, allow execution */
	}

	/* Call frame rescue module for actual rescue logic */
	sbe_frame_rescue_one_check(render_info, frame_boost->one_check_delay);

	frame_boost->vsync_boost_active = 0;
	frame_boost->last_vsync_id = 0;

	sbe_put_tree_lock(__func__);
}

/**
 * sbe_frame_rescue_timer_one_callback - One-VSync hrtimer callback
 * @timer: The hrtimer instance for one-VSync
 *
 * Schedules the one-stage work for processing in process context.
 * Note: one_work_vsync_id is now assigned in on_frame_start when vsync_boost_active,
 * for consistency with buffer_filter_vsync_id handling.
 *
 * Return: HRTIMER_NORESTART
 */
static enum hrtimer_restart sbe_frame_rescue_timer_one_callback(struct hrtimer *timer)
{
	struct sbe_frame_boost *frame_boost;

	frame_boost = container_of(timer, struct sbe_frame_boost, vsync_boost_one);
	if (!frame_boost) {
		frame_rescue_trace("[FRAME_RESCUE] one_callback: frame_boost is NULL\n");
		return HRTIMER_NORESTART;
	}

	frame_boost->one_work_fired_gen = frame_boost->one_work_gen;

	/* Queue request for one vsync rescue */
	sbe_rescue_queue_request(frame_boost, SBE_RESCUE_REQ_ONE);

	return HRTIMER_NORESTART;
}

/**
 * sbe_frame_rescue_timeout_callback - Rescue timeout hrtimer callback
 * @timer: The hrtimer instance used to timeout an ongoing rescue
 *
 * Schedules timeout work to end an in-flight rescue operation in process context.
 *
 * Return: HRTIMER_NORESTART
 */
static enum hrtimer_restart sbe_frame_rescue_timeout_callback(struct hrtimer *timer)
{
	struct sbe_frame_boost *frame_boost;

	frame_boost = container_of(timer, struct sbe_frame_boost, rescue_timeout_timer);
	if (!frame_boost) {
		frame_rescue_trace("[FRAME_RESCUE] timeout_callback: frame_boost is NULL\n");
		return HRTIMER_NORESTART;
	}

	frame_boost->rescue_timeout_fired_gen = frame_boost->rescue_timeout_gen;

	/* Queue request for rescue timeout */
	sbe_rescue_queue_request(frame_boost, SBE_RESCUE_REQ_TIMEOUT);

	return HRTIMER_NORESTART;
}

/**
 * sbe_do_rescue_timeout_work - Stop rescue due to timeout
 * @frame_boost: Pointer to the frame boost structure
 *
 * Finds the render_info and ends any ongoing rescue with RESCUE_TYPE_TIME_OUT,
 * then clears timeout bookkeeping flags.
 */
static void sbe_do_rescue_timeout_work(struct sbe_frame_boost *frame_boost)
{
	struct sbe_render_info *render_info = NULL;
	int pool_idx;

	if (!frame_boost) {
		frame_rescue_trace("[FRAME_RESCUE] timeout_work: frame_boost is NULL\n");
		return;
	}

	/* Get pool item to access owner and index */
	pool_idx = frame_boost->timer_pool_index;

	sbe_get_tree_lock(__func__);

	/* Gen pairing check: only the timeout paired with current rescue can stop it */
	if (frame_boost->rescue_timeout_fired_gen != frame_boost->rescue_timeout_gen) {
		frame_rescue_trace("timeout_work: stale gen fired=%u cur=%u, skip pid=%d\n",
				frame_boost->rescue_timeout_fired_gen,
				frame_boost->rescue_timeout_gen, frame_boost->pid);
		sbe_put_tree_lock(__func__);
		return;
	}

	render_info = sbe_get_render_info(frame_boost->pid, frame_boost->bufferId, 0);
	if (!render_info) {
		frame_rescue_trace("[FRAME_RESCUE] timeout_work: render_info is NULL (pool_idx=%d)\n",
				pool_idx);
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	/* Verify this pool item still belongs to this render_info */
	if (pool_idx != render_info->timer_pool_index) {
		frame_rescue_trace("[FRAME_RESCUE] timeout_work: owner mismatch (pool_idx=%d)\n",
				pool_idx);
		render_info->timer_pool_index = FRAME_BOOST_POOL_INVALID_INDEX;
		sbe_put_tree_lock(__func__);
		/* Release pool slot */
		sbe_put_timer_to_pool(pool_idx);
		return;
	}

	if (render_info->sbe_rescue && render_info->sbe_rescuing_frame_id > 0) {
		/* Use max u64 as frame id to stop any ongoing rescue */
		sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_END, 0,
				RESCUE_TYPE_TIME_OUT, 0, ~0ULL);
		frame_rescue_trace("timeout_work: pid=%d stop rescue by timeout (pool_idx=%d)",
				render_info->pid, pool_idx);
	}

	sbe_put_tree_lock(__func__);
}

/**
 * sbe_update_frame_step_for_frame_info - Monotonic frame step update
 * @frame_info: Frame info holder
 * @frame_step: New step to set (see FRAME_STEP_*), defaults allowed
 *
 * Updates cur_frame_step if the new value is >= current step, or equals
 * FRAME_STEP_DEFAULT. Logs the update when applied.
 */
void sbe_update_frame_step_for_frame_info(struct hwui_frame_info *frame_info, int frame_step)
{
	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !frame_info
			|| frame_step < FRAME_STEP_DEFAULT || frame_step > FRAME_STEP_DRAW_FRAME_END)
		return;

		/* Check if new state is not less than old state (except FRAME_STEP_DEFAULT) */
	if (frame_step == FRAME_STEP_DEFAULT ||
			frame_step >= frame_info->cur_frame_step) {
		frame_info->cur_frame_step = frame_step;

		frame_rescue_trace("update_frame_step: frame_id=%llu step=%d\n",
				frame_info->frameID, frame_step);
	}
}

/**
 * sbe_frame_rescue_on_qudeq - Handle queue/dequeue buffer event
 * @render_info: Pointer to render info structure
 * @qudeq: 0 for dequeue buffer, 1 for queue buffer
 * @startend: 1 for start, 0 for end
 * @frame_id: Frame ID associated with this event
 *
 * Called when queue/dequeue buffer events occur. This function updates
 * frame step information based on the qudeq and startend parameters.
 */
void sbe_frame_rescue_on_qudeq(struct sbe_render_info *render_info,
				int qudeq, unsigned int startend, unsigned long long ts)
{
	int frame_step;
	struct hwui_frame_info *frame_info;
	struct hwui_frame_info *target_frame = NULL;
	unsigned long long max_frame_id = 0;
	int i;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return;

	/* Search for the frame with largest frameID that satisfies the conditions:
	 * 1. frameID > 0 (valid frame)
	 * 2. frame_step in range [FRAME_STEP_DRAW_FRAME_START, FRAME_STEP_DRAW_FRAME_END)
	 * Note: tmp_hwui_frame_info_arr is a circular buffer pool, so we need to
	 * scan all entries to find the most recent (largest frameID) valid frame
	 */
	for (i = 0; i < HWUI_MAX_FRAME_SAME_TIME; i++) {
		frame_info = render_info->tmp_hwui_frame_info_arr[i];

		/* Skip invalid frames (frame_id == 0) */
		if (!frame_info || frame_info->frameID == 0)
			continue;

		/* Check if frame_step is in valid range */
		if (frame_info->cur_frame_step >= FRAME_STEP_DRAW_FRAME_START
				&& frame_info->cur_frame_step < FRAME_STEP_DRAW_FRAME_END) {
			/* Select frame with largest frameID (most recent) */
			if (frame_info->frameID > max_frame_id) {
				max_frame_id = frame_info->frameID;
				target_frame = frame_info;
			}
		}
	}

	/* Determine frame_step based on qudeq and startend parameters:
	 * qudeq = 0: dequeue buffer
	 * qudeq = 1: queue buffer
	 * startend = 1: start
	 * startend = 0: end
	 */
	if (qudeq == 0) {
		/* Dequeue buffer */
		if (startend == 1) {
			if (target_frame)
				target_frame->dequeue_start_ts = ts;
			frame_step = FRAME_STEP_DRAW_FRAME_DEQUEUE_START;
		} else {
			if (target_frame && target_frame->dequeue_start_ts > 0)
				target_frame->dequeue_dur_ts = ts - target_frame->dequeue_start_ts;
			frame_step = FRAME_STEP_DRAW_FRAME_DEQUEUE_END;
		}
	} else {
		/* Queue buffer */
		if (startend == 1) {
			if (target_frame)
				target_frame->queue_start_ts = ts;
			frame_step = FRAME_STEP_DRAW_FRAME_QUEUE_START;
		} else {
			if (target_frame && target_frame->queue_start_ts > 0)
				target_frame->queue_dur_ts = ts - target_frame->queue_start_ts;
			frame_step = FRAME_STEP_DRAW_FRAME_QUEUE_END;
			render_info->queue_count++;
			if (render_info->cur_buffer_count > 0) {
				render_info->cur_buffer_count++;
				sbe_systrace_c(render_info->pid, render_info->buffer_id,
						render_info->cur_buffer_count, "[ux]cur_buffer_count");
			}
		}
	}

	/* Update frame step for the selected frame */
	if (target_frame)
		sbe_update_frame_step_for_frame_info(target_frame, frame_step);
}

/**
 * sbe_frame_rescue_on_drawframe_start - Handle draw frame start event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is starting draw
 * @ts: Timestamp of the event
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when draw frame starts. This function updates frame step to
 * FRAME_STEP_DRAW_FRAME_START.
 */
int sbe_frame_rescue_on_drawframe_start(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags)
{
	struct hwui_frame_info *frame_info;
	int ret = 0;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return ret;

	frame_rescue_trace("on_drawframe_start: pid=%d frame_id=%llu\n",
			render_info->pid, frame_id);

	/* Get frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	/* Update frame step to indicate draw frame has started */
	if (!frame_info)
		frame_info = get_valid_hwui_frame_info_from_pool(render_info);

	if (frame_info) {
		// render callback not from uithread!!! new frame
		if (frame_info->cur_frame_step != FRAME_STEP_DO_FRAME_TRAVERSAL) {
			frame_info->frame_source = FRAME_SOURCE_SINGLE_RENDER_DRAWFRAME;
			frame_info->frameID = frame_id;
			frame_info->start_ts = ts;
			ret = 1;//new frame
		}
		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_DRAW_FRAME_START);
	}

	return ret;
}

/**
 * sbe_frame_rescue_on_dispatchframe_start - Handle dispatch frame start event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is starting dispatch
 * @ts: Timestamp of the event
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when dispatch frame starts. This function updates frame step to
 * FRAME_STEP_DRAW_FRAME_START for single render dispatch source.
 */
void sbe_frame_rescue_on_dispatchframe_start(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags)
{
	struct hwui_frame_info *frame_info;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return;

	frame_rescue_trace("on_dispatchframe_start: pid=%d frame_id=%llu\n",
			render_info->pid, frame_id);

	/* Get or allocate frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (!frame_info)
		frame_info = get_valid_hwui_frame_info_from_pool(render_info);

	if (frame_info) {
		/* Mark as single render dispatch source */
		frame_info->frame_source = FRAME_SOURCE_SINGLE_RENDER_DISPATCH;
		frame_info->frameID = frame_id;
		frame_info->start_ts = ts;
		/* Update frame step to indicate dispatch frame has started */
		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_DRAW_FRAME_START);
	}
}

/**
 * sbe_frame_rescue_on_dispatchframe_end - Handle dispatch frame end event
 * @render_info: Pointer to render info structure
 * @frame_id: Frame ID that is ending dispatch
 * @ts: Timestamp of the event
 * @frame_flags: Frame flags (if applicable)
 *
 * Called when dispatch frame ends. This function updates frame step to
 * FRAME_STEP_DRAW_FRAME_END for single render dispatch source.
 */
void sbe_frame_rescue_on_dispatchframe_end(struct sbe_render_info *render_info,
				unsigned long long frame_id,
				unsigned long long ts, long long frame_flags)
{
	struct hwui_frame_info *frame_info;

	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return;

	frame_rescue_trace("on_dispatchframe_end: pid=%d frame_id=%llu\n",
			render_info->pid, frame_id);

	/* Get frame_info for this frame_id */
	frame_info = get_hwui_frame_info_by_frameid(render_info, frame_id);
	if (frame_info) {
		frame_info->end_ts = ts;
		/* Update frame step to indicate dispatch frame has ended */
		sbe_update_frame_step_for_frame_info(frame_info, FRAME_STEP_DRAW_FRAME_END);
	}
}

/**
 * sbe_frame_rescue_on_hwui_scroll - Handle HWUI scroll event
 * @pid: Process ID
 * @start: Scroll start (1) or end (0)
 *
 * Called when HWUI scroll event occurs. When scroll ends (start==0),
 * this function checks if there's an active rescue and terminates it
 * with RESCUE_TYPE_TIME_OUT.
 */
void sbe_frame_rescue_on_hwui_scroll(struct sbe_render_info *render_info, int start, int mask)
{
	if (!frame_rescue_enable  || frame_rescue_alloc_fail || !render_info)
		return;

	frame_rescue_trace("hwui_scroll: rescue=%d, pid=%d, start=%d, cf_id=%lld, lf_id=%lld",
			render_info->sbe_rescue, render_info->pid,
			start, render_info->cur_frame_id,
			render_info->last_frame_id);

	if (start) {
		render_info->last_frame_end_time = 0;
		render_info->render_ctrl_type |= CTRL_TYPE_SCROLLING;

		/* Increment scroll count and reset current scroll statistics */
		if (dynamic_checkpoint_enable && render_info->frame_boost) {
			render_info->frame_boost->scroll_count++;
			render_info->frame_boost->current_scroll_heavy_frame_count = 0;
			render_info->frame_boost->current_scroll_half_rescue_count = 0;

			frame_rescue_trace("hwui_scroll: START scroll_count=%d adjustment=%d\n",
				render_info->frame_boost->scroll_count,
				render_info->frame_boost->dynamic_half_offset_adjustment);
		}

		//update rescue check point!!!
		//after vendor android U, sf set 60hz app duration as 16.6,
		//because UX give CPU capacity base on  1 vsync,
		//when app duration is 16.6, may meet the boundary,
		//so need rescue more faster
		if ((mask & (1 << SBE_MOVEING)) != 0 && render_info->target_fps < 90)
			rescue_one_offset = 15;
		else
			rescue_one_offset = 0;
	} else {
		render_info->render_ctrl_type &= (~CTRL_TYPE_SCROLLING);

		/* Dynamic checkpoint adjustment on scroll end */
		if (dynamic_checkpoint_enable && render_info->frame_boost
					&& render_info->frame_boost->frame_count > 100
					&& render_info->frame_boost->scroll_count >= min_scroll_count_for_adjustment) {
			int half_rescue_count = render_info->frame_boost->current_scroll_half_rescue_count;
			int heavy_frame_count = render_info->frame_boost->current_scroll_heavy_frame_count;
			int frame_count = render_info->frame_boost->frame_count;

			frame_rescue_trace("hwui_scroll: END scroll=%d half_rescue=%d heavy=%d\n",
				render_info->frame_boost->scroll_count, half_rescue_count, heavy_frame_count);

			/* Check if all half rescues were heavy frames */
			if (half_rescue_count > 0) {
				int heavy_rescue_ratio = div_u64((unsigned long long)heavy_frame_count * 100,
						half_rescue_count);
				int heavy_frame_ratio = div_u64((unsigned long long)heavy_frame_count * 100,
						frame_count);

				frame_rescue_trace("hwui_scroll: heavy_rescue_ratio=%d f_ratio=%d threshold=%d\n",
					heavy_rescue_ratio, heavy_frame_ratio, heavy_frame_ratio_threshold);

				/* Move half_check forward by checkpoint_adjustment_percent */
				if (heavy_rescue_ratio >= heavy_frame_ratio_threshold && heavy_frame_ratio > 50)
					render_info->frame_boost->dynamic_half_offset_adjustment =
						-checkpoint_adjustment_percent;
				else if (render_info->frame_boost->dynamic_half_offset_adjustment != 0)
					render_info->frame_boost->dynamic_half_offset_adjustment = 0;

			}
			frame_rescue_trace("hwui_scroll: half_check adj by %d%%, new adjustment=%d\n",
						checkpoint_adjustment_percent,
						render_info->frame_boost->dynamic_half_offset_adjustment);
		}

		if (render_info->frame_boost)
			render_info->frame_boost->frame_count = 0;

		//stop any rescue
		if (render_info->sbe_rescue) {
			//there is a frame running, boost util frame end
			if (render_info->cur_frame_id < 0) {
				sbe_do_rescue_timeout(render_info, SBE_RESCUE_MODE_END,
							0, RESCUE_TYPE_TIME_OUT, 0, ~0ULL);
				/*
				 * sbe_do_rescue_timeout(END) cancels buffer_filter_timer and
				 * rescue_timeout_timer, but does NOT cancel vsync_boost_half /
				 * vsync_boost_one timers.  Cancel them explicitly here so they
				 * cannot fire and trigger a new rescue after scroll ends.
				 */
				sbe_frame_rescue_cancel_rescue(render_info);
			} else if (render_info->frame_boost) {
				struct sbe_frame_boost *pool_fb;

				sbe_frame_rescue_cancel(render_info, 0);

				pool_fb = query_frame_boost_from_pool(render_info->timer_pool_index,
						render_info->pid, render_info->buffer_id);
				if (pool_fb) {
					pool_fb->rescue_next_frame = 0;
					pool_fb->update_frame_id = 0;
				}
			}
		} else
			sbe_frame_rescue_cancel(render_info, 0);

		if (render_info->frame_boost) {
			if (render_info->frame_boost->buffer_filter_lead_drop_count > 10)
				render_info->frame_boost->buffer_filter_disable = DISABLE_BUFFER_FILTER_MIN_COUNT;
			else if (render_info->frame_boost->buffer_filter_disable > 0)
				render_info->frame_boost->buffer_filter_disable--;

			render_info->frame_boost->buffer_filter_lead_drop_count = 0;
		}

		/* Clear recorded frameID for this PID when scroll ends */
		sbe_record_frameid(render_info->pid, 0);
		frame_rescue_trace("hwui_scroll: END cleared frameID for pid=%d\n", render_info->pid);
	}
}

/**
 * sbe_get_rescue_type_by_pid - Query recorded rescue_type for a PID
 * @pid: Process ID to query
 *
 * Public interface to query the rescue_type that was recorded for the
 * given PID during the last rescue operation.
 *
 * Return: rescue_type flags if found, 0 if not found or not recorded
 */
int sbe_get_rescue_type_by_pid(int pid)
{
	return sbe_query_rescue_type(pid);
}

/**
 * sbe_record_frameid_by_pid - Record frameID for a PID at DRAWFRAME_END
 * @pid: Process ID
 * @frameid: Frame ID to record
 *
 * Public interface to record the frameID for a given PID when DRAWFRAME_END
 * event occurs (start==2 in sbe_notify_hwui_frame_hint). This function should
 * be called from sbe_notify_hwui_frame_hint to record the frameID.
 */
void sbe_record_frameid_by_pid(int pid, int frameid)
{
	sbe_record_frameid(pid, frameid);
}

/**
 * sbe_get_frameid_by_pid - Query recorded frameID for a PID
 * @pid: Process ID to query
 *
 * Public interface to query the frameID that was recorded for the
 * given PID during the last DRAWFRAME_END event (start==2).
 *
 * Return: frameID if found, 0 if not found or not recorded
 */
int sbe_get_frameid_by_pid(int pid)
{
	return sbe_query_frameid(pid);
}

/**
 * sbe_frame_rescue_init - Initialize frame rescue module
 *
 * Return: 0 on success, negative error code on failure
 */
int sbe_frame_rescue_init(void)
{
	/* Module parameters for tuning */
	frame_rescue_enable = 0;
	frame_rescue_debug = 0;
	frame_rescue_mode = (DYNAMIC_RESCUE_BUFFER_FILTER | DYNAMIC_RESCUE_CONTINUE_RESCUE);
	update_frame_rescue_feature_option(0);

	/* Timer offset parameters (in percentage, 0-100) */
	rescue_half_p = 50;  /* Default: 50% of frame_interval */
	rescue_one_p = 100;  /* Default: 100% of frame_interval */
	rescue_timeout = 70; /* Default: 70ms */
	rescue_one_offset = 0;

	buffer_filter_threshold = 3; /* Default: 3 frames */
	buffer_filter_delay = 1;

	sbe_frame_boost_pool_init();

	/* Initialize dedicated rescue thread */
	if (sbe_rescue_thread_init() < 0) {
		pr_err("[SBE] failed to init rescue thread\n");
		/* Cleanup on failure */
		sbe_frame_boost_pool_exit();
		return -ENOMEM;
	}

	return 0;
}

/**
 * sbe_frame_rescue_exit - Cleanup frame rescue module
 */
void sbe_frame_rescue_exit(void)
{
	/* Cleanup dedicated rescue thread */
	sbe_rescue_thread_exit();

	sbe_frame_boost_pool_exit();
}
