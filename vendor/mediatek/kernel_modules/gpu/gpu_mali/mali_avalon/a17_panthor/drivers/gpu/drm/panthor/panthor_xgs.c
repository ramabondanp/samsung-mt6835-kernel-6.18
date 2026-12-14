// SPDX-License-Identifier: GPL-2.0 or MIT
/* Copyright 2025 ARM Limited. All rights reserved. */

#include <drm/drm_drv.h>
#include <drm/drm_gem.h>
#include <drm/drm_managed.h>
#include <drm/gpu_scheduler.h>
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
#include <drm/arm_panthor_drm.h>
#else
#include <drm/panthor_drm.h>
#endif /* CONFIG_MALI_MTK_COMMON */

#include <linux/iosys-map.h>
#include <linux/pm_runtime.h>

#include "panthor_xgs.h"
#include "panthor_device.h"
#include "panthor_gem.h"
#include "panthor_mmu.h"
#include "panthor_sched.h"
#include "panthor_syncobj.h"
#include "panthor_trace.h"
#include "panthor_regs.h"

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE) && IS_ENABLED(CONFIG_MALI_MTK_ERROR_MONITOR)
#include <aee.h>
#endif /* CONFIG_MTK_AEE_FEATURE, CONFIG_MALI_MTK_ERROR_MONITOR */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
#include <linux/dma-fence-array.h>
#include <platform/mtk_platform_common.h>
#include <platform/mtk_platform_common/mtk_platform_extra_fence_debug.h>

#define MTK_FST_HARD_TIMEOUT_MS		10000
#define MTK_FST_DUMP_INTERVAL_MS	1000
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
#include <ged_mali_event.h>
#include <platform/mtk_platform_common/mtk_platform_mali_event.h>
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */

#if IS_ENABLED(CONFIG_MALI_MTK_HWIF_ITER_DUMP)
#include "platform/mtk_platform_common/mtk_platform_debug_iter_cshw_dump.h"
#endif /* CONFIG_MALI_MTK_HWIF_ITER_DUMP */

/**
 * struct panthor_xgs_queue - Scheduling group object
 */
struct panthor_xgs_queue {
	/** @refcount: Reference count */
	struct kref refcount;

	/** @lock: Lock to synchronize access to this queue */
	struct mutex lock;

	/** @handle: integer value used by user to refer to this queue */
	u32 handle;

	/** @ptdev: Panthor device for which this queue was created */
	struct panthor_device *ptdev;

	/** @pfile: Panthor file which the queue belongs to */
	struct panthor_file *pfile;

	/** @pool: Panthor queue pool the queue is associated with */
	struct panthor_xgs_queue_pool *pool;

	/** @vm: VM associated with this XGS queue */
	struct panthor_vm *vm;

	/** @eventfd_sync_update_ctx: eventfd context to signal on XGS set ops */
	struct eventfd_ctx *eventfd_sync_update_ctx;

	/** @scheduler: scheduler instance used to execute XGS jobs */
	struct drm_gpu_scheduler scheduler;

	/** @entity: Scheduler entity with XGS jobs */
	struct drm_sched_entity entity;

	/** @fence_ctx: Fence context fields. */
	struct {
		/**
		 * @fence_ctx.lock: Used to protect access to all fences allocated by
		 * this context.
		 */
		spinlock_t lock;

		/**
		 * @fence_ctx.id: Fence context ID.
		 *
		 * Allocated with dma_fence_context_alloc().
		 */
		u64 id;

		/** @fence_ctx.seqno: Sequence number of the last initialized fence. */
		atomic64_t seqno;

		/**
		 * @fence_ctx.in_flight_jobs: List containing all in-flight jobs.
		 *
		 * Used to keep track and signal panthor_job::done_fence when the
		 * synchronization object attached to the queue is signaled.
		 */
		struct list_head in_flight_jobs;

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
		spinlock_t in_queue_fence_lock;
		struct list_head in_queue_fence_wait_jobs;
		struct list_head in_queue_fence_signal_jobs;
		struct list_head in_queue_jobs;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
	} fence_ctx;

	/** @destroyed: True if queue is marked for destruction and should not be used */
	bool destroyed;

	/** @has_error: True if queue has a CQS inherited error */
	bool has_error;

	/**
	 * @release_work: Work used to release XGS queue resources.
	 *
	 * We need to postpone the queue release to avoid a deadlock,
	 * otherwise "free_job" could end up calling back into DRM sched.
	 */
	struct work_struct release_work;

	/** @rcu: For safe freeing of exported dma fences */
	struct rcu_head rcu;

	/**
	 * @job_count: Total job number of jobs added to queue since construction
	 *
	 * Note this value is not decremented when jobs finish
	 */
	atomic_t job_count;
};

/*
 * We currently set the maximum of XGS queues per file to an arbitrary low value.
 * But this can be updated if we need more.
 */
#define MAX_XGS_QUEUES_PER_POOL 128

/*
 * Mark added on an entry of XGS queue pool Xarray to identify if the queue
 * has been fully initialized and can be accessed elsewhere in the driver code.
 */
#define QUEUE_REGISTERED XA_MARK_1

/**
 * struct panthor_xgs_queue_pool - XGS queue pool
 *
 * Each file get assigned a XGS queue pool.
 */
struct panthor_xgs_queue_pool {
	/** @xa: Xarray used to manage XGS queue handles. */
	struct xarray xa;

	/** @xgs_wq: Workqueue for scheduling fence wait and fence signal timeout jobs. */
	struct workqueue_struct *xgs_wq;

	/** @refcount: Reference count. */
	struct kref refcount;
};

/**
 * struct panthor_xgs_job - Used to manage XGS job
 */
struct panthor_xgs_job {
	/** @base: Inherit from drm_sched_job. */
	struct drm_sched_job base;

	/** @refcount: Reference count. */
	struct kref refcount;

	/** @queue: XGS queue this job will be pushed to. */
	struct panthor_xgs_queue *queue;

	/** @ops: List of XGS operations to execute */
	struct drm_panthor_xgs_op *ops;

	/** @ops_count: Number of operations in the ops array */
	u32 ops_count;

	/** @syncobj_p: Pointer to an array of panthor_syncobj pointers */
	struct panthor_syncobj **syncobj_p;

	/** @done_fence: Fence signaled when the job is finished or cancelled. */
	struct dma_fence *done_fence;

	/** @node: Node used to insert job into in_flight_jobs list of queue */
	struct list_head node;

	/** @flags: Submit flags saved for the job */
	u32 flags;

	/** @id: Unique job identifier relative to parent queue */
	u32 id;

	/** @deps_error: Negative error code if dependencies have errors else 0 */
	int deps_error;

	/**
	 * @release_work: Work used to release XGS job resources.
	 *
	 * We need to postpone the job release to avoid being called
	 * from an atomic context
	 */
	struct work_struct release_work;

	/** @deps_timeout_work: Dependencies timeout handling workqueue task. */
	struct delayed_work deps_timeout_work;

	/** @fence_signal_timeout_work: Fence signal timeout handling workqueue task. */
	struct delayed_work fence_signal_timeout_work;

	/** @fst_error: Negative error code if fence signal timeout occurs. */
	int fst_error;

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	unsigned int deps_elapsed_ms;
	unsigned int fst_elapsed_ms;
	struct list_head fence_wait_node;
	struct list_head fence_signal_node;
	struct list_head in_queue_node;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
};

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
atomic_t mtk_fst_seq = ATOMIC_INIT(0);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

static const char * const ops_names[] = {
	[DRM_PANTHOR_XGS_OP_WAIT_LE] = "DRM_PANTHOR_XGS_OP_WAIT_LE",
	[DRM_PANTHOR_XGS_OP_WAIT_GT] = "DRM_PANTHOR_XGS_OP_WAIT_GT",
	[DRM_PANTHOR_XGS_OP_SIGNAL_SET] = "DRM_PANTHOR_XGS_OP_SIGNAL_SET",
	[DRM_PANTHOR_XGS_OP_SIGNAL_ADD] = "DRM_PANTHOR_XGS_OP_SIGNAL_ADD",
};

static int panthor_xgs_try_run_job(struct panthor_xgs_job *job);

static void panthor_xgs_job_queue_fence_signal_timer(struct panthor_xgs_job *job)
{
	struct panthor_xgs_queue *queue = job->queue;

	queue_delayed_work(queue->pool->xgs_wq,
			   &job->fence_signal_timeout_work,
			   msecs_to_jiffies(CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_MS));
}

static pid_t queue_owner_pid(struct panthor_xgs_queue *queue)
{
	pid_t pid = 0;

	rcu_read_lock();
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	if (queue->pfile)
		pid = pid_nr(rcu_dereference(queue->pfile->drm_file->pid));
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
	pid = pid_nr(rcu_dereference(queue->pfile->drm_file->pid));
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
	rcu_read_unlock();

	return pid;
}

#define xgs_queue_print(queue, fmt, ...) \
({ \
	lockdep_assert_held(&queue->lock); \
	if (!queue->destroyed) { \
		panthor_device_print((queue)->ptdev, \
					 "ctx: %d_%lld, xgs: %u, " fmt, \
					 queue_owner_pid(queue), (queue)->pfile->drm_file->client_id, \
					 (queue)->handle, ##__VA_ARGS__); \
	} \
})

static const char *xgs_fence_get_driver_name(struct dma_fence *fence)
{
	return "panthor";
}

static const char *xgs_fence_get_timeline_name(struct dma_fence *fence)
{
	return "xgs-fence";
}

static void xgs_fence_free(struct dma_fence *fence)
{
	dma_fence_free(fence);
}

static const struct dma_fence_ops panthor_xgs_fence_ops = {
	.get_driver_name = xgs_fence_get_driver_name,
	.get_timeline_name = xgs_fence_get_timeline_name,
	.release = xgs_fence_free,
};

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
#define DRM_PANTHOR_XGS_OP_COMPLETED (1 << 15)
static void xgs_print_fence_info(struct panthor_xgs_queue *queue, const char *prefix,
				 struct dma_fence *fence)
{
	struct dma_fence *dump_fence;
	struct dma_fence_array *array;

	if (!fence) {
		xgs_queue_print(queue, "%s NONE\n", prefix);
		return;
	}

	/*
	 * Use RCU-safe variant to defend against use-after-free:
	 * dma_fence_get_rcu() returns NULL when refcount has dropped to 0,
	 * which dma_fence_get() cannot detect (it would WARN and then
	 * dereference freed ops, leading to a kernel exception).
	 *
	 * The rcu_read_lock() ensures the fence memory itself is not
	 * reclaimed (kfree_rcu/call_rcu) while we are inspecting it.
	 *
	 * Note: xgs_queue_print()/panthor_device_print() may take a mutex
	 * which can sleep, so it MUST NOT be called inside the
	 * rcu_read_lock() critical section. We therefore acquire a fence
	 * reference via dma_fence_get_rcu() and immediately drop the RCU
	 * lock; the held refcount keeps the fence alive for subsequent
	 * field accesses.
	 */
	rcu_read_lock();
	dump_fence = dma_fence_get_rcu(fence);
	rcu_read_unlock();
	if (!dump_fence) {
		xgs_queue_print(queue, "%s NONE\n", prefix);
		return;
	}

	array = to_dma_fence_array(dump_fence);

	if (array) {
		for (u32 j = 0; j < array->num_fences; j++) {
			struct dma_fence *f;

			/* array->fences[j] may also be racing with release;
			 * use RCU-safe get to filter out dead entries.
			 * Drop the RCU lock immediately after acquiring a
			 * reference, since xgs_queue_print() may sleep.
			 */
			rcu_read_lock();
			f = dma_fence_get_rcu(array->fences[j]);
			rcu_read_unlock();
			if (!f) {
				xgs_queue_print(queue,
						"%s[array:%u] NONE\n",
						prefix, j);
				continue;
			}

			xgs_queue_print(queue,
					"%s[array:%u] (context#seqno): %lld#%lld, driver: %s, timeline: %s, signaled: %d\n",
					prefix, j,
					f->context, f->seqno,
					f->ops->get_driver_name(f),
					f->ops->get_timeline_name(f),
					dma_fence_is_signaled(f));
			dma_fence_put(f);
		}
	} else {
		xgs_queue_print(queue,
				"%s(context#seqno): %lld#%lld, driver: %s, timeline: %s, signaled: %d\n",
				prefix,
				dump_fence->context, dump_fence->seqno,
				dump_fence->ops->get_driver_name(dump_fence),
				dump_fence->ops->get_timeline_name(dump_fence),
				dma_fence_is_signaled(dump_fence));
	}

	dma_fence_put(dump_fence);
}

static const char *xgs_job_kind_name(struct panthor_xgs_job *job)
{
	u32 op_type;

	if (!xa_empty(&job->base.dependencies))
		return "fence_wait";

	if (!job->ops_count)
		return "fence_signal";

	if (job->ops_count != 1)
		return "sync_batch";

	op_type = job->ops[0].op & ~DRM_PANTHOR_XGS_OP_COMPLETED;

	switch (op_type) {
	case DRM_PANTHOR_XGS_OP_WAIT_LE:
	case DRM_PANTHOR_XGS_OP_WAIT_GT:
		return "sync_wait";
	case DRM_PANTHOR_XGS_OP_SIGNAL_SET:
		return "sync_set";
	case DRM_PANTHOR_XGS_OP_SIGNAL_ADD:
		return "sync_add";
	default:
		return "sync_op";
	}
}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

static void xgs_queue_pool_release(struct kref *kref)
{
	struct panthor_xgs_queue_pool *pool =
		container_of(kref, struct panthor_xgs_queue_pool, refcount);

	destroy_workqueue(pool->xgs_wq);
	pool->xgs_wq = NULL;

	kfree(pool);
}

static void xgs_queue_pool_put(struct panthor_xgs_queue_pool *pool)
{
	if (pool)
		kref_put(&pool->refcount, xgs_queue_pool_release);
}

static struct panthor_xgs_queue_pool *xgs_queue_pool_get(struct panthor_xgs_queue_pool *pool)
{
	if (pool)
		kref_get(&pool->refcount);

	return pool;
}

static void xgs_queue_release_work(struct work_struct *work)
{
	struct panthor_xgs_queue *queue = container_of(work, struct panthor_xgs_queue,
							   release_work);
	trace_panthor_vm_xgs_queue_release_work(queue->ptdev, queue->vm, queue);

	if (!queue->destroyed)
		drm_sched_entity_destroy(&queue->entity);

	if (queue->scheduler.ready)
		drm_sched_fini(&queue->scheduler);

	panthor_vm_put(queue->vm);

	if (queue->eventfd_sync_update_ctx)
		eventfd_ctx_put(queue->eventfd_sync_update_ctx);

	xgs_queue_pool_put(queue->pool);

	mutex_destroy(&queue->lock);

	kfree_rcu(queue, rcu);
}

static void xgs_queue_release(struct kref *kref)
{
	struct panthor_xgs_queue *queue = container_of(kref, struct panthor_xgs_queue, refcount);
	struct panthor_device *ptdev = queue->ptdev;

	drm_WARN_ON(&ptdev->base, !list_empty(&queue->fence_ctx.in_flight_jobs));

	queue_work(panthor_cleanup_wq, &queue->release_work);
}

static struct panthor_xgs_queue *xgs_queue_get(struct panthor_xgs_queue *queue)
{
	if (queue)
		kref_get(&queue->refcount);

	return queue;
}

static inline void xgs_pre_error_barrier(struct panthor_xgs_job *job)
{
	lockdep_assert_held(&job->queue->lock);

	if (job->flags & DRM_PANTHOR_XGS_QUEUE_SUBMIT_ERROR_BARRIER_PRE) {
		job->flags &= ~DRM_PANTHOR_XGS_QUEUE_SUBMIT_ERROR_BARRIER_PRE;
		job->queue->has_error = false;
	}
}

static inline void xgs_post_error_barrier(struct panthor_xgs_job *job)
{
	lockdep_assert_held(&job->queue->lock);

	if (job->flags & DRM_PANTHOR_XGS_QUEUE_SUBMIT_ERROR_BARRIER_POST) {
		job->flags &= ~DRM_PANTHOR_XGS_QUEUE_SUBMIT_ERROR_BARRIER_POST;
		job->queue->has_error = false;
	}
}

static void xgs_queue_recheck(struct panthor_xgs_queue *queue)
{
	struct panthor_xgs_job *job, *tmp;
	int ret;

	mutex_lock(&queue->lock);

	list_for_each_entry_safe(job, tmp, &queue->fence_ctx.in_flight_jobs, node) {
		ret = panthor_xgs_try_run_job(job);

		if (ret != -EBUSY) {
			/* completed or failed */
			list_del_init(&job->node);

			if (ret)
				dma_fence_set_error(job->done_fence, -ETIMEDOUT);

			dma_fence_signal(job->done_fence);
			trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm,
							   queue, &job->base, ret);

			/* Ditch ref we took when adding it to the in_flight_jobs */
			panthor_xgs_job_put(&job->base);
		}
	}

	mutex_unlock(&queue->lock);
}

#if !IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
/* Internal flag to mark operations as completed. Avoid clashes with drm_panthor_xgs_op_flags */
#define DRM_PANTHOR_XGS_OP_COMPLETED (1 << 15)
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

static int panthor_xgs_wait(struct panthor_xgs_job *job, struct drm_panthor_xgs_op *xgs_op,
				struct panthor_syncobj *syncobj)
{
	struct panthor_xgs_queue *queue = job->queue;
	int ret;
	u64 value;

	if (xgs_op->flags & DRM_PANTHOR_XGS_OP_COMPLETED)
		return 0;

	trace_panthor_vm_xgs_job_op_wait(queue->ptdev, queue->vm, queue,
					 &job->base, xgs_op);

	value = panthor_syncobj_get_value(syncobj);

	ret = -EBUSY;

	if ((xgs_op->op == DRM_PANTHOR_XGS_OP_WAIT_LE && value <= xgs_op->value) ||
		(xgs_op->op == DRM_PANTHOR_XGS_OP_WAIT_GT && value > xgs_op->value)) {
		ret = 0;
		xgs_op->flags |= DRM_PANTHOR_XGS_OP_COMPLETED;

		if (xgs_op->flags &  DRM_PANTHOR_XGS_OP_INHERIT_ERROR_WAIT) {
			if (panthor_syncobj_get_error(syncobj))
				queue->has_error = true;
		}
	}

	return ret;
}

static void
panthor_xgs_signal(struct panthor_xgs_job *job, struct drm_panthor_xgs_op *xgs_op,
		   struct panthor_syncobj *syncobj, u32 error)
{
	struct panthor_xgs_queue *queue = job->queue;
	u64 value;

	lockdep_assert_held(&queue->lock);

	if (xgs_op->flags & DRM_PANTHOR_XGS_OP_COMPLETED)
		return;

	trace_panthor_vm_xgs_job_op_signal(queue->ptdev, queue->vm, queue,
					   &job->base, xgs_op);

	value = panthor_syncobj_get_value(syncobj);

	if (xgs_op->op == DRM_PANTHOR_XGS_OP_SIGNAL_SET)
		value = xgs_op->value;
	else if (xgs_op->op == DRM_PANTHOR_XGS_OP_SIGNAL_ADD)
		value += xgs_op->value;

	if (!error)
		panthor_syncobj_signal(syncobj, value);
	else
		panthor_syncobj_signal_with_error(syncobj, value, error);

	if (!queue->destroyed)
		panthor_sched_sync_update(queue->pfile);

	if (queue->eventfd_sync_update_ctx)
		eventfd_signal(queue->eventfd_sync_update_ctx);

	if (pm_runtime_get_if_in_use(queue->ptdev->base.dev) > 0) {
		/* All sync wait ops will be re-evaluated when we ding the global doorbell */
		gpu_write(queue->ptdev, CSF_DOORBELL(CSF_GLB_DOORBELL_ID), 1);
		pm_runtime_put_autosuspend(queue->ptdev->base.dev);
	}

	xgs_op->flags |= DRM_PANTHOR_XGS_OP_COMPLETED;
}

static int panthor_xgs_try_run_job(struct panthor_xgs_job *job)
{
	int i;
	int err_wait = 0;
	struct drm_panthor_xgs_op *xgs_op;

	lockdep_assert_held(&job->queue->lock);

	trace_panthor_vm_xgs_job_try_run(job->queue->ptdev, job->queue->vm, job->queue, &job->base);

	xgs_pre_error_barrier(job);

	for (i = 0; i < job->ops_count; i++) {
		xgs_op = &job->ops[i];

		switch (xgs_op->op & ~DRM_PANTHOR_XGS_OP_COMPLETED) {
		case DRM_PANTHOR_XGS_OP_WAIT_LE:
		case DRM_PANTHOR_XGS_OP_WAIT_GT:
			if (!err_wait)
				err_wait = panthor_xgs_wait(job, &job->ops[i], job->syncobj_p[i]);
			if (err_wait == -EBUSY)
				return err_wait;
			break;
		case DRM_PANTHOR_XGS_OP_SIGNAL_SET:
		case DRM_PANTHOR_XGS_OP_SIGNAL_ADD:
			panthor_xgs_signal(job, &job->ops[i], job->syncobj_p[i],
					   job->queue->has_error);
			break;
		default:
			/* unknown operation, assume this could be a critical error */
			err_wait = -EINVAL;
			break;
		}
	}

	xgs_post_error_barrier(job);

	return err_wait;
}

static void
panthor_xgs_job_signal_all_with_error(struct panthor_xgs_job *job)
{
	struct drm_panthor_xgs_op *xgs_op;
	struct panthor_xgs_queue *queue = job->queue;

	lockdep_assert_held(&queue->lock);

	queue->has_error = true;

	for (int i = 0; i < job->ops_count; i++) {
		xgs_op = &job->ops[i];

		switch (xgs_op->op) {
		case DRM_PANTHOR_XGS_OP_SIGNAL_SET:
		case DRM_PANTHOR_XGS_OP_SIGNAL_ADD:
			panthor_xgs_signal(job, &job->ops[i], job->syncobj_p[i], queue->has_error);
			break;
		default:
			continue;
		}
	}
}

static struct dma_fence *panthor_xgs_run_job(struct drm_sched_job *sched_job)
{
	struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);
	struct panthor_xgs_queue *queue = job->queue;
	struct dma_fence *done_fence;
	int err, ret;

	trace_panthor_vm_xgs_job_run(queue->ptdev, queue->vm, queue, &job->base);

	if (IS_ENABLED(CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_DUMP))
		/* All dependencies have now been resolved. */
		cancel_delayed_work_sync(&job->deps_timeout_work);

	guard(mutex)(&queue->lock);
	err = queue->destroyed ? -ECANCELED : job->fst_error ?: job->deps_error;
	if (err) {
		panthor_xgs_job_signal_all_with_error(job);
		xgs_post_error_barrier(job);
		trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm, queue,
						   &job->base, err);

		return ERR_PTR(err);
	}

	ret = panthor_xgs_try_run_job(job);
	if (ret == -EBUSY) {
		dma_fence_init(job->done_fence,
			&panthor_xgs_fence_ops,
			&queue->fence_ctx.lock,
			queue->fence_ctx.id,
			atomic64_inc_return(&queue->fence_ctx.seqno));

		done_fence = dma_fence_get(job->done_fence);
		panthor_xgs_job_get(&job->base);

		list_add_tail(&job->node, &queue->fence_ctx.in_flight_jobs);

		trace_panthor_vm_xgs_job_run_deferred(queue->ptdev, queue->vm, queue, &job->base,
							  atomic64_read(&queue->fence_ctx.seqno));
	} else if (ret) {
		done_fence = ERR_PTR(ret);
		trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm, queue, &job->base, ret);
	} else {
		/* job completed immediately, no need to return fence */
		done_fence = NULL;
		trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm, queue, &job->base, ret);
	}

	return done_fence;
}

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
static void xgs_queue_dump(struct panthor_xgs_queue *queue, u32 fst_seq)
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
static void xgs_queue_dump(struct panthor_xgs_queue *queue)
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
{
	struct panthor_xgs_job *job, *tmp;
	int current_job_id = 0;
	struct drm_panthor_xgs_op *xgs_op;
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	unsigned long index;
	struct dma_fence *dependent_fence;
	struct dma_fence *job_finish_fence;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	guard(mutex)(&queue->lock);

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	list_for_each_entry_safe(job, tmp, &queue->fence_ctx.in_queue_jobs, in_queue_node) {
		struct dma_fence *done_fence = job->done_fence;
		const char *job_kind = xgs_job_kind_name(job);

		xa_for_each(&job->base.dependencies, index, dependent_fence) {
			char prefix[96];

			snprintf(prefix, sizeof(prefix),
				 "[FST_SEQ_%d] list_idx=%d, job_id=%u, dependent_fence ",
				 fst_seq, current_job_id, job->id);
			xgs_print_fence_info(queue, prefix, dependent_fence);
		}

		for (u32 i = 0; i < job->ops_count; i++) {
			u64 live_value = 0;
			int live_error = 0;
			u32 op_type;

			xgs_op = &job->ops[i];
			/* Mask out internal completion flag before indexing ops_names[]
			 * to avoid UBSAN array-out-of-bounds when DRM_PANTHOR_XGS_OP_COMPLETED
			 * bit is set on an in-flight op.
			 */
			op_type = xgs_op->op & ~DRM_PANTHOR_XGS_OP_COMPLETED;
			if (job->syncobj_p && job->syncobj_p[i]) {
				live_value = panthor_syncobj_get_value(job->syncobj_p[i]);
				live_error = panthor_syncobj_get_error(job->syncobj_p[i]);
			}

			xgs_queue_print(queue,
					"[FST_SEQ_%d] list_idx=%d, job_id=%u, cqs_obj=%u, xgs_op=%s(0x%x), addr=0x%llx, value=%lld, live=0x%llx, live_error=%d\n",
					fst_seq, current_job_id, job->id, i,
					op_type < ARRAY_SIZE(ops_names) && ops_names[op_type] ?
						ops_names[op_type] : "unknown",
					xgs_op->op,
					(unsigned long long)xgs_op->addr,
					(long long)xgs_op->value,
					(unsigned long long)live_value,
					live_error);
		}

		if (done_fence) {
			char prefix[96];

			snprintf(prefix, sizeof(prefix),
				 "[FST_SEQ_%d] list_idx=%d, job_id=%u, job_done_fence ",
				 fst_seq, current_job_id, job->id);
			xgs_print_fence_info(queue, prefix, done_fence);
		}

		job_finish_fence = &job->base.s_fence->finished;
		if (job_finish_fence) {
			char prefix[96];

			snprintf(prefix, sizeof(prefix),
				 "[FST_SEQ_%d] list_idx=%d, job_id=%u, job_finish_fence ",
				 fst_seq, current_job_id, job->id);
			xgs_print_fence_info(queue, prefix, job_finish_fence);
		}

		current_job_id++;
	}
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
	list_for_each_entry_safe(job, tmp, &queue->fence_ctx.in_flight_jobs, node) {
		struct dma_fence *done_fence = job->done_fence;

		for (u32 i = 0; i < job->ops_count; i++) {
			xgs_op = &job->ops[i];
			xgs_queue_print(queue,
					"in_flight_job: %d, cqs_obj: %d, xgs_op: %s, addr: 0x%llx, value: %lld\n",
					current_job_id, i,
					ops_names[xgs_op->op],
					xgs_op->addr, xgs_op->value);
		}

		if (done_fence)
			xgs_queue_print(queue,
					"in_flight_job: %d, done_fence (context#seqno): %lld#%lld, driver: %s, timeline: %s\n",
					current_job_id, done_fence->context,
					done_fence->seqno,
					xgs_fence_get_driver_name(done_fence),
					xgs_fence_get_timeline_name(done_fence));

		current_job_id++;
	}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
}

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
static void xgs_queue_dump_all(struct panthor_device *ptdev, u32 fst_seq)
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
static void xgs_queue_dump_all(struct panthor_device *ptdev)
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
{
	struct drm_device *ddev = &ptdev->base;
	struct drm_file *file;

	guard(mutex)(&ddev->filelist_mutex);

	list_for_each_entry(file, &ddev->filelist, lhead) {
		unsigned long i;
		struct panthor_file *ptfile = file->driver_priv;
		struct panthor_xgs_queue *queue;

		xa_lock(&ptfile->xgs_queues->xa);

		xa_for_each(&ptfile->xgs_queues->xa, i, queue) {
			xgs_queue_get(queue);
			xa_unlock(&ptfile->xgs_queues->xa);

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
			xgs_queue_dump(queue, fst_seq);
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
			xgs_queue_dump(queue);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

			xa_lock(&ptfile->xgs_queues->xa);
			panthor_xgs_queue_put(queue);
		}
		xa_unlock(&ptfile->xgs_queues->xa);
	}
}

static void xgs_deps_timeout_worker(struct work_struct *data)
{
	struct panthor_xgs_job *job =
		container_of(to_delayed_work(data), struct panthor_xgs_job,
				 deps_timeout_work);
	struct panthor_xgs_queue *queue = job->queue;
	unsigned long index;
	struct dma_fence *dep;

	guard(mutex)(&queue->lock);
	if (queue->destroyed)
		return;

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	job->deps_elapsed_ms += CONFIG_DRM_PANTHOR_FENCE_WAIT_TIMEOUT_MS;

	/* Periodically report the FENCE_WAIT timeout and dump dependency info
	 * until all dependencies are signalled (cancelled in panthor_xgs_run_job).
	 */
	xa_for_each(&job->base.dependencies, index, dep) {
		char prefix[48];

		snprintf(prefix, sizeof(prefix), "FENCE_WAIT timeout(%u ms elapsed), ", job->deps_elapsed_ms);
		xgs_print_fence_info(queue, prefix, dep);
	}

	/* Re-arm the timer to keep reporting until the fence is signalled. */
	queue_delayed_work(queue->pool->xgs_wq, &job->deps_timeout_work,
			msecs_to_jiffies(CONFIG_DRM_PANTHOR_FENCE_WAIT_TIMEOUT_MS));
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
	/* FENCE_WAIT timeout is only dumping dependency information,
	 * no error handling or recovery needed.
	 */
	xgs_queue_print(queue, "FENCE_WAIT timeout(%d ms)\n",
			CONFIG_DRM_PANTHOR_FENCE_WAIT_TIMEOUT_MS);

	xa_for_each(&job->base.dependencies, index, dep) {
		xgs_queue_print(queue,
				"job dependency_fence #%d (context#seqno): %lld#%lld, driver: %s, timeline: %s\n",
				index,
				dep->context, dep->seqno,
				dep->ops->get_driver_name(dep),
				dep->ops->get_timeline_name(dep));
	}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
}

static void xgs_fence_signal_timeout_worker(struct work_struct *data)
{
	struct panthor_xgs_job *job =
		container_of(to_delayed_work(data), struct panthor_xgs_job,
			     fence_signal_timeout_work);
	struct panthor_xgs_queue *queue = job->queue;
	struct panthor_xgs_job *tmp;
	int ret;
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	struct panthor_xgs_job *in_flight_job = NULL;
	bool is_extra_dump_enable = false;
	u32 fst_seq = 0;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	scoped_guard(mutex, &queue->lock) {
		if (queue->destroyed)
			return;
	}

	if (job->base.s_fence &&
		dma_fence_is_signaled(&job->base.s_fence->finished)) {
		return;
	}

	/*
	 * If the access window is closed, the GPU cannot make progress.
	 * Rearm the timer to avoid a false FENCE_SIGNAL timeout.
	 */
	if (!panthor_has_gpu_access(queue->ptdev)) {
		scoped_guard(mutex, &queue->lock) {
			xgs_queue_print(queue,
					"FENCE_SIGNAL timer rearmed, no GPU access\n");
		}
		panthor_xgs_job_queue_fence_signal_timer(job);
		return;
	}

	job->fst_elapsed_ms += CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_MS;
	is_extra_dump_enable = (job->fst_elapsed_ms == MTK_FST_DUMP_INTERVAL_MS) && (mtk_common_extra_fence_debug_mode() > EXTRA_FENCE_DEBUG_MODE_NONE);

	/* Dump at 2000ms, 3000ms intervals */
	if ((job->fst_elapsed_ms == (MTK_FST_DUMP_INTERVAL_MS * 2)) ||
		(job->fst_elapsed_ms == (MTK_FST_DUMP_INTERVAL_MS * 3)) || is_extra_dump_enable) {
		fst_seq = atomic_inc_return(&mtk_fst_seq);
		if (job->base.s_fence) {
			struct dma_fence *fence = &job->base.s_fence->finished;
			scoped_guard(mutex, &queue->lock) {
				xgs_queue_print(queue,
					"[FST_SEQ_%d] FENCE_SIGNAL timeout(%u ms elapsed), context#seqno: %lld#%lld\n",
					fst_seq, job->fst_elapsed_ms, fence->context, fence->seqno);
			}
		}
#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
		{
			struct mtk_common_debug_args dbg_args = {
				.flags = MTK_DBG_ARG_FLAG_CALLER | MTK_DBG_ARG_FLAG_FST_SEQ,
				.caller = __func__,
				.fst_seq = fst_seq,
			};

			mtk_common_debug(MTK_COMMON_DBG_CSF_DUMP_ITER_HWIF_LOCKED,
					 MTK_DBG_HOOK_MALI_FENCE_SIGNAL_TIMEOUT,
					 &dbg_args);
			mtk_common_debug(MTK_COMMON_DBG_DUMP_INFRA_STATUS,
					 MTK_DBG_HOOK_MALI_FENCE_SIGNAL_TIMEOUT,
					 &dbg_args);
			mtk_common_debug(MTK_COMMON_DBG_DUMP_GIC_STATUS,
					 MTK_DBG_HOOK_MALI_FENCE_SIGNAL_TIMEOUT,
					 &dbg_args);
		}
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */
		xgs_queue_dump_all(queue->ptdev, fst_seq);
		panthor_sched_signal_groups(queue->ptdev, queue->vm);
		panthor_sched_dump_all_group_gpuq(queue->ptdev, fst_seq);
	}


#if IS_ENABLED(CONFIG_MALI_MTK_MBRAIN_SUPPORT)
	if ((job->fst_elapsed_ms >= (MTK_FST_DUMP_INTERVAL_MS)) && (job->fst_elapsed_ms <= (MTK_FST_DUMP_INTERVAL_MS * 5))) {
		ged_mali_event_notify_fence_timeout_event(queue_owner_pid(queue), FENCE_TYPE_KCPU_QUEUE, job->fst_elapsed_ms/1000);
	}
#endif /* CONFIG_MALI_MTK_MBRAIN_SUPPORT */

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE) && IS_ENABLED(CONFIG_MALI_MTK_ERROR_MONITOR)
	/* Dump KernelAPI DB at 3000ms interval */
	if (job->fst_elapsed_ms == (MTK_FST_DUMP_INTERVAL_MS * 3)) {
		char db_name[32];
		struct timespec64 kernel_time;
		ktime_get_ts64(&kernel_time);
		if (snprintf(db_name, 32, "GPU_EFST_3s_%d_%lld", fst_seq, kernel_time.tv_sec) > 0)
			aee_kernel_exception(db_name, "GPU external fence signal timeout 3s");
		else
			aee_kernel_exception("GPU_EFST_3s", "GPU external fence signal timeout 3s");
	}
#endif /* CONFIG_MTK_AEE_FEATURE, CONFIG_MALI_MTK_ERROR_MONITOR */

	if (job->fst_elapsed_ms < MTK_FST_HARD_TIMEOUT_MS) {
		spin_lock(&queue->fence_ctx.in_queue_fence_lock);
		/* Check if job still in the in_flight_fence_signal list */
		/* Re-arm the timer to keep reporting until hard timeout or fence signal. */
		if (!list_empty(&job->fence_signal_node))
			panthor_xgs_job_queue_fence_signal_timer(job);
		spin_unlock(&queue->fence_ctx.in_queue_fence_lock);
		return;
	}

	scoped_guard(mutex, &queue->lock) {
		/* Hard timeout reached: force-signal all fences with error. */
		xgs_queue_print(queue,
				"FENCE_SIGNAL hard timeout(%d ms) reached, forcing signal with error\n",
				MTK_FST_HARD_TIMEOUT_MS);
	}
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
	scoped_guard(mutex, &queue->lock) {
		if (queue->destroyed ||
			dma_fence_is_signaled(&job->base.s_fence->finished))
			return;

		/*
		 * If the access window is closed, the GPU cannot make progress.
		 * Rearm the timer to avoid a false FENCE_SIGNAL timeout.
		 */
		if (!panthor_has_gpu_access(queue->ptdev)) {
			xgs_queue_print(queue,
					"FENCE_SIGNAL timer rearmed, no GPU access\n");
			panthor_xgs_job_queue_fence_signal_timer(job);
			return;
		}

		xgs_queue_print(queue, "FENCE_SIGNAL timeout(%d ms)\n",
				CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_MS);
	}

	if (IS_ENABLED(CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_DUMP)) {
		/* Dump jobs, queues and groups information. */
		xgs_queue_dump_all(queue->ptdev);
		panthor_sched_signal_groups(queue->ptdev, queue->vm);
		panthor_sched_dump_vm_group_gpuq(queue->ptdev, queue->vm);
	}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	job->fst_error = -ETIMEDOUT;

	scoped_guard(mutex, &queue->lock) {
		panthor_xgs_job_signal_all_with_error(job);

		/* Cancel all in flight jobs with error flag */
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
		list_for_each_entry_safe(in_flight_job, tmp, &queue->fence_ctx.in_flight_jobs, node) {
			ret = panthor_xgs_try_run_job(in_flight_job);
			if (ret != -EBUSY) {
				list_del_init(&in_flight_job->node);

				if (ret)
					dma_fence_set_error(in_flight_job->done_fence, -ETIMEDOUT);

				dma_fence_signal(in_flight_job->done_fence);
				trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm,
								queue, &in_flight_job->base, ret);

				xgs_post_error_barrier(in_flight_job);

				/* Ditch ref we took when adding it to the in_flight_jobs */
				panthor_xgs_job_put(&in_flight_job->base);
			}
		}
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
		list_for_each_entry_safe(job, tmp, &queue->fence_ctx.in_flight_jobs, node) {
			ret = panthor_xgs_try_run_job(job);
			if (ret) {
				list_del_init(&job->node);

				dma_fence_set_error(job->done_fence, -ETIMEDOUT);

				dma_fence_signal(job->done_fence);
				trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm,
								   queue, &job->base, ret);

				xgs_post_error_barrier(job);

				/* Ditch ref we took when adding it to the in_flight_jobs */
				panthor_xgs_job_put(&job->base);
			}
		}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

		xgs_queue_print(queue, "FENCE_SIGNAL forced with error flag\n");
	}
}

static enum drm_gpu_sched_stat
panthor_xgs_job_timedout(struct drm_sched_job *sched_job)
{
	struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);
	struct panthor_xgs_queue *queue = job->queue;

	trace_panthor_vm_xgs_job_timedout(queue->ptdev, queue->vm, queue, sched_job);

#if !IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	if (IS_ENABLED(CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_DUMP)) {
#if IS_ENABLED(CONFIG_MALI_MTK_DEBUG_DUMP)
		struct mtk_common_debug_args dbg_args = {
			.flags = MTK_DBG_ARG_FLAG_CALLER,
			.caller = __func__,
		};

		mtk_common_debug(MTK_COMMON_DBG_CSF_DUMP_ITER_HWIF_LOCKED,
				 MTK_DBG_HOOK_MALI_FENCE_SIGNAL_TIMEOUT, &dbg_args);
		mtk_common_debug(MTK_COMMON_DBG_DUMP_INFRA_STATUS,
				 MTK_DBG_HOOK_MALI_FENCE_SIGNAL_TIMEOUT, &dbg_args);
#endif /* CONFIG_MALI_MTK_DEBUG_DUMP */
		/* Dump jobs, queues and groups information. */
		xgs_queue_dump_all(queue->ptdev);
		panthor_sched_signal_groups(queue->ptdev, queue->vm);
		panthor_sched_dump_vm_group_gpuq(queue->ptdev, queue->vm);
	}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	scoped_guard(mutex, &queue->lock) {
		panthor_xgs_job_signal_all_with_error(job);
		xgs_post_error_barrier(job);
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
		if (!list_empty(&job->node)) {
			list_del_init(&job->node);
			dma_fence_set_error(job->done_fence, -ETIMEDOUT);
			dma_fence_signal(job->done_fence);
			trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm,
							   queue, sched_job, -ETIMEDOUT);
			/* Ditch ref we took when adding it to the in_flight_jobs */
			panthor_xgs_job_put(sched_job);
		}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
	}

	/* Synchronize against the drm_sched_run_job_work() potentially accessing
	 * the memory for the timed out job. The memoy for the job will be freed
	 * from the free_job() callback only.
	 * The job completion fence i.e. 'sched_job->s_fence->finished' will be
	 * signaled with -ECANCELED error when drm_sched_start() is called.
	 * If the job actually completes (i.e. 'job->done_fence' is signaled) in
	 * parallel to the timedout_job callback then the job completion fence
	 * would be signaled with success or error, depending on how 'job->done_fence'
	 * was signaled.
	 */
	drm_sched_stop(&queue->scheduler, sched_job);
	drm_sched_start(&queue->scheduler, 0);

	return DRM_GPU_SCHED_STAT_RESET;
}

static void panthor_xgs_free_job(struct drm_sched_job *sched_job)
{
	struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);
	struct panthor_xgs_queue *queue = job->queue;

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	spin_lock(&queue->fence_ctx.in_queue_fence_lock);
	if (!list_empty(&job->fence_wait_node))
		list_del_init(&job->fence_wait_node);
	spin_unlock(&queue->fence_ctx.in_queue_fence_lock);
	cancel_delayed_work_sync(&job->deps_timeout_work);

	spin_lock(&queue->fence_ctx.in_queue_fence_lock);
	if (!list_empty(&job->fence_signal_node))
		list_del_init(&job->fence_signal_node);
	spin_unlock(&queue->fence_ctx.in_queue_fence_lock);
	cancel_delayed_work_sync(&job->fence_signal_timeout_work);

	mutex_lock(&queue->lock);
	if (!list_empty(&job->in_queue_node))
		list_del_init(&job->in_queue_node);
	mutex_unlock(&queue->lock);

	/* Launch the fence wait timeout timer if next job is fence wait */
	mutex_lock(&queue->lock);
	spin_lock(&queue->fence_ctx.in_queue_fence_lock);
	struct panthor_xgs_job *in_flight_fence_wait_first_job;
	struct panthor_xgs_job *in_queue_first_job;
	in_flight_fence_wait_first_job =
		list_first_entry_or_null(&queue->fence_ctx.in_queue_fence_wait_jobs, struct panthor_xgs_job, fence_wait_node);
	in_queue_first_job =
		list_first_entry_or_null(&queue->fence_ctx.in_queue_jobs, struct panthor_xgs_job, in_queue_node);
	if (in_flight_fence_wait_first_job &&
		in_queue_first_job &&
		in_flight_fence_wait_first_job == in_queue_first_job) {
		queue_delayed_work(queue->pfile->xgs_queues->xgs_wq, &in_flight_fence_wait_first_job->deps_timeout_work,
				msecs_to_jiffies(CONFIG_DRM_PANTHOR_FENCE_WAIT_TIMEOUT_MS));
	}
	spin_unlock(&queue->fence_ctx.in_queue_fence_lock);
	mutex_unlock(&queue->lock);

#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	mutex_lock(&queue->lock);

	/* Check if the job node has already been removed from in_flight_jobs list */
	if (list_empty(&job->node)) {
		mutex_unlock(&queue->lock);
		goto job_put;
	}

	list_del_init(&job->node);

	/* Ditch ref we took when adding it to the in_flight_jobs */
	panthor_xgs_job_put(&job->base);

	mutex_unlock(&queue->lock);

job_put:
	drm_sched_job_cleanup(sched_job);
	panthor_xgs_job_put(sched_job);
}

static const struct drm_sched_backend_ops panthor_xgs_sched_ops = {
	.run_job = panthor_xgs_run_job,
	.timedout_job = panthor_xgs_job_timedout,
	.free_job = panthor_xgs_free_job,
};

int panthor_xgs_queue_create(struct panthor_file *pfile, struct panthor_vm *vm,
				 int eventfd_sync_update, u32 *handle)
{
	struct panthor_device *ptdev = pfile->ptdev;
	struct panthor_xgs_queue_pool *xgs_queue_pool = pfile->xgs_queues;
	struct panthor_xgs_queue *queue;
	struct drm_gpu_scheduler *drm_sched;
	int ret;
	u32 qid;
	struct eventfd_ctx *ctx;

	queue = kzalloc(sizeof(*queue), GFP_KERNEL);
	if (!queue)
		return -ENOMEM;

	init_rcu_head(&queue->rcu);
	kref_init(&queue->refcount);
	INIT_LIST_HEAD(&queue->fence_ctx.in_flight_jobs);
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	INIT_LIST_HEAD(&queue->fence_ctx.in_queue_jobs);
	INIT_LIST_HEAD(&queue->fence_ctx.in_queue_fence_wait_jobs);
	INIT_LIST_HEAD(&queue->fence_ctx.in_queue_fence_signal_jobs);
	spin_lock_init(&queue->fence_ctx.in_queue_fence_lock);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
	INIT_WORK(&queue->release_work, xgs_queue_release_work);
	queue->ptdev = ptdev;
	queue->vm = panthor_vm_get(vm);
	queue->has_error = false;
	atomic_set(&queue->job_count, 0);

	mutex_init(&queue->lock);

	if (eventfd_sync_update >= 0) {
		ctx = eventfd_ctx_fdget(eventfd_sync_update);
		ret = PTR_ERR_OR_ZERO(ctx);
		if (ret)
			goto err_put_queue;
		queue->eventfd_sync_update_ctx = ctx;
	}

	down_read(&ptdev->scheduler->job_timeout_lock);
	const struct drm_sched_init_args sched_args = {
		.ops = &panthor_xgs_sched_ops,
		.num_rqs = 1,
		.credit_limit = 1,
		.timeout = ptdev->scheduler->job_timeout,
		.name = "panthor_xgs",
		.dev = ptdev->base.dev,
	};

	ret = drm_sched_init(&queue->scheduler, &sched_args);
	up_read(&ptdev->scheduler->job_timeout_lock);
	if (ret)
		goto err_put_queue;

	drm_sched = &queue->scheduler;
	ret = drm_sched_entity_init(&queue->entity, 0, &drm_sched, 1, NULL);
	if (ret)
		goto err_put_queue;

	queue->fence_ctx.id = dma_fence_context_alloc(1);
	spin_lock_init(&queue->fence_ctx.lock);

	ret = xa_alloc(&xgs_queue_pool->xa, &qid, queue,
			   XA_LIMIT(1, MAX_XGS_QUEUES_PER_POOL), GFP_KERNEL);
	if (ret)
		goto err_put_queue;

	queue->handle = qid;
	*handle = qid;
	queue->pfile = pfile;
	queue->pool = xgs_queue_pool_get(xgs_queue_pool);

	trace_panthor_vm_xgs_queue_create(pfile->ptdev, vm, queue);

	xa_set_mark(&xgs_queue_pool->xa, qid, QUEUE_REGISTERED);

	return 0;

err_put_queue:
	panthor_xgs_queue_put(queue);
	return ret;
}

int panthor_xgs_queue_destroy(struct panthor_file *pfile, u32 handle)
{
	struct panthor_xgs_queue_pool *pool = pfile->xgs_queues;
	struct panthor_xgs_queue *queue;
	struct panthor_xgs_job *job, *tmp;
	int err = -ECANCELED;

	if (!xa_get_mark(&pool->xa, handle, QUEUE_REGISTERED))
		return -EINVAL;

	queue = xa_erase(&pool->xa, handle);
	if (!queue)
		return -EINVAL;

	trace_panthor_vm_xgs_queue_destroy(pfile->ptdev, queue->vm, queue);

	mutex_lock(&queue->lock);

	queue->destroyed = true;
	mutex_unlock(&queue->lock);

	/*
	 * Stop the scheduler entity. This prevents queued jobs that have not
	 * reached run_job() yet from being dispatched, and causes jobs still
	 * pending on the entity to complete with an error.
	 */
	drm_sched_entity_fini(&queue->entity);

	mutex_lock(&queue->lock);

#if !IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	queue->pfile = NULL;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	list_for_each_entry_safe(job, tmp, &queue->fence_ctx.in_flight_jobs, node) {
		list_del_init(&job->node);
		dma_fence_set_error(job->done_fence, err);
		dma_fence_signal(job->done_fence);
		trace_panthor_vm_xgs_job_completed(queue->ptdev, queue->vm, queue, &job->base, err);
		/* Ditch ref we took when adding it to the in_flight_jobs */
		panthor_xgs_job_put(&job->base);
	}

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	list_for_each_entry_safe(job, tmp, &queue->fence_ctx.in_queue_jobs, in_queue_node) {
		list_del_init(&job->in_queue_node);
	}
	/* Postpone the pfile destroy after job's work stopped */
	queue->pfile = NULL;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	mutex_unlock(&queue->lock);

	panthor_xgs_queue_put(queue);

	return 0;
}

void panthor_xgs_queue_put(struct panthor_xgs_queue *queue)
{
	if (queue)
		kref_put(&queue->refcount, xgs_queue_release);
}

struct panthor_vm *panthor_xgs_queue_vm(struct panthor_xgs_queue *queue)
{
	return queue->vm;
}

int panthor_xgs_queue_pool_create(struct panthor_file *pfile)
{
	struct panthor_xgs_queue_pool *pool;

	pool = kzalloc(sizeof(*pool), GFP_KERNEL);
	if (!pool)
		return -ENOMEM;

	xa_init_flags(&pool->xa, XA_FLAGS_ALLOC1);
	pfile->xgs_queues = pool;
	pfile->xgs_queues->xgs_wq = alloc_workqueue("xgs_wq_%d", WQ_UNBOUND | WQ_MEM_RECLAIM, 0,
							pfile->aid);
	if (!pfile->xgs_queues->xgs_wq) {
		kfree(pfile->xgs_queues);
		pfile->xgs_queues = NULL;
		return -ENOMEM;
	}

	kref_init(&pool->refcount);

	return 0;
}

void panthor_xgs_queue_pool_destroy(struct panthor_file *pfile)
{
	struct panthor_xgs_queue_pool *pool = pfile->xgs_queues;
	struct panthor_xgs_queue *queue;
	unsigned long i;

	if (IS_ERR_OR_NULL(pool))
		return;

	xa_for_each(&pool->xa, i, queue)
		panthor_xgs_queue_destroy(pfile, i);

	xa_destroy(&pool->xa);

	pfile->xgs_queues = NULL;

	xgs_queue_pool_put(pool);
}

struct panthor_xgs_queue *panthor_xgs_queue_pool_get_xgs_queue(struct panthor_xgs_queue_pool *pool,
								   unsigned long handle)
{
	struct panthor_xgs_queue *queue;

	xa_lock(&pool->xa);
	queue = xgs_queue_get(xa_find(&pool->xa, &handle, handle, QUEUE_REGISTERED));
	xa_unlock(&pool->xa);

	return queue;
}

void panthor_xgs_queue_pool_recheck(struct panthor_file *ptfile)
{
	unsigned long i;
	struct panthor_xgs_queue *queue;

	xa_lock(&ptfile->xgs_queues->xa);
	xa_for_each_marked(&ptfile->xgs_queues->xa, i, queue, QUEUE_REGISTERED) {
		xgs_queue_get(queue);
		xa_unlock(&ptfile->xgs_queues->xa);

		xgs_queue_recheck(queue);

		panthor_xgs_queue_put(queue);
		xa_lock(&ptfile->xgs_queues->xa);
	}
	xa_unlock(&ptfile->xgs_queues->xa);
}

static void xgs_job_release_work(struct work_struct *work)
{
	struct panthor_xgs_job *job = container_of(work, struct panthor_xgs_job, release_work);

	drm_WARN_ON(&job->queue->ptdev->base, !list_empty(&job->node));

	if (IS_ENABLED(CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_DUMP))
		cancel_delayed_work_sync(&job->deps_timeout_work);

	cancel_delayed_work_sync(&job->fence_signal_timeout_work);

	if (job->base.s_fence)
		drm_sched_job_cleanup(&job->base);

	if (job->done_fence && job->done_fence->ops)
		dma_fence_put(job->done_fence);
	else
		dma_fence_free(job->done_fence);

	panthor_xgs_queue_put(job->queue);
	kvfree(job->ops);
	for (int i = 0; i < job->ops_count; i++)
		panthor_syncobj_release(job->syncobj_p[i]);
	kfree(job->syncobj_p);
	kfree(job);
}

static void xgs_job_release(struct kref *kref)
{
	struct panthor_xgs_job *job = container_of(kref, struct panthor_xgs_job, refcount);
	struct panthor_device *ptdev = job->queue->ptdev;

	drm_WARN_ON(&ptdev->base, !list_empty(&job->node));

	queue_work(panthor_cleanup_wq, &job->release_work);
}

struct drm_sched_job *panthor_xgs_job_get(struct drm_sched_job *sched_job)
{
	if (sched_job) {
		struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);

		kref_get(&job->refcount);
	}

	return sched_job;
}

void panthor_xgs_job_put(struct drm_sched_job *sched_job)
{
	struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);

	if (sched_job)
		kref_put(&job->refcount, xgs_job_release);
}

void panthor_xgs_job_update_resvs(struct drm_exec *exec, struct drm_sched_job *sched_job)
{
	struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);

	panthor_vm_update_resvs(job->queue->vm, exec, &sched_job->s_fence->finished,
				DMA_RESV_USAGE_BOOKKEEP, DMA_RESV_USAGE_WRITE);
}

u32 panthor_xgs_queue_id(const struct panthor_xgs_queue *queue)
{
	if (!queue)
		return 0;

	return queue->fence_ctx.id;
}

u32 panthor_xgs_job_id(const struct drm_sched_job *job)
{
	if (!job)
		return 0;

	struct panthor_xgs_job *xgs_job = container_of(job, struct panthor_xgs_job, base);

	return xgs_job->id;
}

/**
 * panthor_xgs_job_deps_cb() - Callback for panthor_xgs_jobs when their fence
 * dependencies are signalled.
 * @fence: Fence which has just been signalled.
 * @cb: The callback object which relates the fence to the job.
 */
static void panthor_xgs_job_deps_cb(struct dma_fence *fence, struct dma_fence_cb *cb)
{
	int err;
	struct panthor_fence_cb *callback = container_of(cb, struct panthor_fence_cb, cb);
	struct panthor_xgs_job *job = container_of(callback->job, struct panthor_xgs_job, base);

	err = dma_fence_get_status_locked(fence);
	if (err < 0) {
		trace_panthor_vm_xgs_job_deps_error(job->queue->ptdev, job->queue->vm, job->queue,
							&job->base, fence, err);
		job->deps_error = err;
	}

	panthor_xgs_job_put(&job->base);
	panthor_fence_cb_destroy(callback);
}

/**
 * panthor_xgs_job_done_cb() - Callback for panthor_xgs_jobs when their done_fence
 *  which is linked to FENCE_SIGNAL commands is signalled.
 * @fence: Fence which has just been signalled.
 * @cb: The callback object which relates the fence to the job.
 */
static void panthor_xgs_job_done_cb(struct dma_fence *fence, struct dma_fence_cb *cb)
{
	struct panthor_fence_cb *callback = container_of(cb, struct panthor_fence_cb, cb);
	struct panthor_xgs_job *job = container_of(callback->job, struct panthor_xgs_job, base);
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	struct panthor_xgs_queue *queue = xgs_queue_get(job->queue);
	struct panthor_xgs_job *in_flight_fence_signal_first_job;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	cancel_delayed_work(&job->fence_signal_timeout_work);

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	if (queue) {
		spin_lock(&queue->fence_ctx.in_queue_fence_lock);

		/* Remove the job's fence signal node from the in_queue_fence_signal_jobs. */
		if (!list_empty(&job->fence_signal_node))
			list_del_init(&job->fence_signal_node);

		/* Find the next fence signal job. */
		in_flight_fence_signal_first_job =
			list_first_entry_or_null(&queue->fence_ctx.in_queue_fence_signal_jobs, struct panthor_xgs_job, fence_signal_node);

		/* Relaunch the timer if found. */
		if (in_flight_fence_signal_first_job)
			panthor_xgs_job_queue_fence_signal_timer(in_flight_fence_signal_first_job);
		spin_unlock(&queue->fence_ctx.in_queue_fence_lock);
		panthor_xgs_queue_put(queue);
	}
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	panthor_xgs_job_put(&job->base);
	panthor_fence_cb_destroy(callback);
}

static int panthor_xgs_job_register_fence_cb(struct drm_sched_job *sched_job,
						 struct dma_fence *fence,
						 dma_fence_func_t fence_signaled_cb)
{
	int ret;
	struct panthor_fence_cb *cb = panthor_fence_cb_create();

	if (!cb)
		return -ENOMEM;

	cb->job = panthor_xgs_job_get(sched_job);

	ret = dma_fence_add_callback(fence, &cb->cb, fence_signaled_cb);
	if (ret == -ENOENT) {
		/* Fence is already signalled, directly call callback */
		fence_signaled_cb(fence, &cb->cb);
		ret = 0;
	}

	return ret;
}

int panthor_xgs_job_register_deps_fence_cb(struct drm_sched_job *sched_job,
					   struct dma_fence *fence)
{
	return panthor_xgs_job_register_fence_cb(sched_job, fence, panthor_xgs_job_deps_cb);
}

void panthor_xgs_job_add_dependency_timer(struct drm_sched_job *sched_job)
{
	struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);
	struct panthor_xgs_queue *queue = job->queue;

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	/* Only apply fence wait timeout timer on top job */
	mutex_lock(&queue->lock);
	if (list_is_first(&job->in_queue_node, &queue->fence_ctx.in_queue_jobs)) {
		queue_delayed_work(queue->pool->xgs_wq, &job->deps_timeout_work,
				msecs_to_jiffies(CONFIG_DRM_PANTHOR_FENCE_WAIT_TIMEOUT_MS));
	}
	mutex_unlock(&queue->lock);

	spin_lock(&queue->fence_ctx.in_queue_fence_lock);
	list_add_tail(&job->fence_wait_node, &queue->fence_ctx.in_queue_fence_wait_jobs);
	spin_unlock(&queue->fence_ctx.in_queue_fence_lock);
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
	queue_delayed_work(queue->pool->xgs_wq, &job->deps_timeout_work,
			   msecs_to_jiffies(CONFIG_DRM_PANTHOR_FENCE_WAIT_TIMEOUT_MS));
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
}

void panthor_xgs_job_add_fence_signal_timer(struct drm_sched_job *sched_job)
{
	struct panthor_xgs_job *job = container_of(sched_job, struct panthor_xgs_job, base);
	struct panthor_xgs_queue *queue = job->queue;
	int ret;

	ret = panthor_xgs_job_register_fence_cb(sched_job, &sched_job->s_fence->finished,
						panthor_xgs_job_done_cb);
	if (ret < 0) {
		scoped_guard(mutex, &queue->lock)
			xgs_queue_print(queue, "FENCE_SIGNAL timer failed to start.\n");
		return;
	}

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	spin_lock(&queue->fence_ctx.in_queue_fence_lock);
	if (list_empty(&queue->fence_ctx.in_queue_fence_signal_jobs))
		panthor_xgs_job_queue_fence_signal_timer(job);
	list_add_tail(&job->fence_signal_node, &queue->fence_ctx.in_queue_fence_signal_jobs);
	spin_unlock(&queue->fence_ctx.in_queue_fence_lock);
#else /* CONFIG_MALI_MTK_FENCE_DEBUG */
	panthor_xgs_job_queue_fence_signal_timer(job);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */
}

struct drm_sched_job *panthor_xgs_job_create(struct panthor_xgs_queue *queue,
						 struct drm_panthor_xgs_op *ops, u32 ops_count,
						 u32 flags, u64 drm_client_id)
{
	struct panthor_xgs_job *job;
	int ret;
	struct panthor_syncobj *syncobj;

	job = kzalloc(sizeof(*job), GFP_KERNEL);
	if (!job)
		return ERR_PTR(-ENOMEM);

	kref_init(&job->refcount);
	INIT_WORK(&job->release_work, xgs_job_release_work);
	INIT_LIST_HEAD(&job->node);
#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	INIT_LIST_HEAD(&job->fence_wait_node);
	INIT_LIST_HEAD(&job->fence_signal_node);
	INIT_LIST_HEAD(&job->in_queue_node);
	job->deps_elapsed_ms = 0;
	job->fst_elapsed_ms = 0;
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	job->queue = xgs_queue_get(queue);
	if (!job->queue) {
		ret = -EINVAL;
		goto err_put_job;
	}

	job->done_fence = kzalloc(sizeof(*job->done_fence), GFP_KERNEL);
	if (!job->done_fence) {
		ret = -ENOMEM;
		goto err_put_job;
	}

	ret = drm_sched_job_init(&job->base, &queue->entity, 1, queue, drm_client_id);
	if (ret)
		goto err_put_job;

	/* If ops_count is 0, then kernel will return ZERO_SIZE_PTR as the pointer
	 * value which is accepted by kfree(), similar to NULL pointer value.
	 */
	job->syncobj_p = kcalloc(ops_count, sizeof(*job->syncobj_p), GFP_KERNEL);
	if (!job->syncobj_p) {
		ret = -ENOMEM;
		goto err_put_job;
	}

	job->ops_count = ops_count;
	for (int i = 0; i < ops_count; i++) {
		syncobj = panthor_syncobj_create(queue->ptdev, queue->vm, ops[i].addr,
					ops[i].format == DRM_PANTHOR_XGS_OP_FORMAT_U64);
		if (IS_ERR(syncobj)) {
			ret = PTR_ERR(syncobj);
			goto err_put_job;
		}
		job->syncobj_p[i] = syncobj;
	}

	/* take ownership of ops array */
	job->ops = ops;
	job->flags = flags;
	job->id = atomic_inc_return(&queue->job_count);
	job->deps_error = 0;

	if (IS_ENABLED(CONFIG_DRM_PANTHOR_FENCE_SIGNAL_TIMEOUT_DUMP))
		INIT_DELAYED_WORK(&job->deps_timeout_work, xgs_deps_timeout_worker);

	INIT_DELAYED_WORK(&job->fence_signal_timeout_work, xgs_fence_signal_timeout_worker);
	job->fst_error = 0;

	trace_panthor_vm_xgs_job_create(queue->ptdev, queue->vm, queue, &job->base);

#if IS_ENABLED(CONFIG_MALI_MTK_FENCE_DEBUG)
	mutex_lock(&queue->lock);
	list_add_tail(&job->in_queue_node, &queue->fence_ctx.in_queue_jobs);
	mutex_unlock(&queue->lock);
#endif /* CONFIG_MALI_MTK_FENCE_DEBUG */

	return &job->base;

err_put_job:
	panthor_xgs_job_put(&job->base);
	return ERR_PTR(ret);
}
