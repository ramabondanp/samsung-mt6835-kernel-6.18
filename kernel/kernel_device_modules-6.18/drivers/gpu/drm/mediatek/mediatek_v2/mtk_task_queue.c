// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#define THIS_FILE_PHASE_OUT_MTKFB
#define __INCLUDE_MTK_LOG_H_FROM_C_FILE__
#include "mtk_log.h"
#undef __INCLUDE_MTK_LOG_H_FROM_C_FILE__

#include "mtk_task_queue.h"

#define log_en 1
/* Logging Macros */
#define tq_dbg(tq, fmt, arg...) do { \
			if (log_en) \
				DDPDBG("[MTK_TQ][%s]%s:" fmt, \
				       mtk_tq_get_name((struct mtk_task_queue *)(tq)), \
				       __func__, ##arg); \
		} while (0)

#define tq_warn(tq, fmt, arg...) do { \
			if (log_en) \
				DDPMSG("[MTK_TQ_WARN][%s]%s:" fmt, \
				       mtk_tq_get_name((struct mtk_task_queue *)(tq)), \
				       __func__, ##arg); \
		} while (0)

#define tq_err(tq, fmt, arg...) do { \
			if (log_en) \
				DDPPR_ERR("[MTK_TQ_ERR][%s]%s:" fmt, \
					  mtk_tq_get_name((struct mtk_task_queue *)(tq)), \
					  __func__, ##arg); \
		} while (0)


struct mtk_task_item {
	struct list_head node;          /* Used when item sits on queue_head or pool_head */
	struct list_head in_flight_node;/* Used when item is in-flight (not on queue, not in pool) */
	void *data;
	struct mtk_task_queue *tq;
	int id;
	bool is_dynamic;   /* Mark if it's a temporary object allocated when the pool is empty */
};

struct mtk_task_queue {
	struct list_head queue_head;    /* Task queue list head */
	struct list_head pool_head;     /* Resource pool list head */
	struct list_head in_flight_head;/* In-flight items (dequeued/get_src but not yet put back) */
	char name[32];

	spinlock_t lock;

	/* Wait queues */
	wait_queue_head_t wait_empty;   /* Wait queue for consumers */
	wait_queue_head_t wait_full;    /* Wait queue for producers */

	tq_item_data_create_fn item_data_create;
	void *create_args;
	tq_item_data_destroy_fn item_data_destroy;

	unsigned int flags;
	unsigned int max_queue_len;     /* Maximum queue length */
	unsigned int curr_queue_len;    /* Current queue length */

	unsigned int pool_size;         /* Maximum resource pool size */
	unsigned int curr_pool_count;   /* Current number of items in the pool */
	unsigned int curr_dynamic_count;/* Current dynamic items allocated outside pool (in-flight) */
	int id_counter;
};

/*
 * Cap the number of dynamic (out-of-pool) items to prevent unbounded
 * allocation when producer/consumer rates mismatch.
 *  - pool_size == 0: pure dynamic mode, keep legacy unlimited behavior.
 *  - pool_size != 0:
 *      - If TQ_ENQ_ALLOC_IF_POOL_EMPTY is set: cap = max(5, 2 * pool_size)
 *      - Otherwise (default): cap = 0, i.e. dynamic alloc is forbidden.
 */
static inline unsigned int mtk_tq_dynamic_cap(struct mtk_task_queue *tq)
{
	unsigned int cap;

	if (tq->pool_size == 0)
		return UINT_MAX;

	if (!(tq->flags & TQ_ENQ_ALLOC_IF_POOL_EMPTY))
		return 0;

	cap = 2 * tq->pool_size;
	if (cap < 5)
		cap = 5;
	return cap;
}

static inline const char *mtk_tq_get_name(struct mtk_task_queue *tq)
{
	return tq ? tq->name : "NA";
}

static void __mtk_tq_dump(struct mtk_task_queue *tq)
{
	if (!tq)
		return;

	tq_dbg(tq, "Dump TQ info: %s\n", tq->name);
	tq_dbg(tq, " flags: 0x%08x\n", tq->flags);
	tq_dbg(tq, " policy: %s | Full:%s | Empty:%s\n",
	       (tq->flags & TQ_LIFO) ? "LIFO" : "FIFO",
	       (tq->flags & TQ_ENQ_REPLACE_IF_FULL) ? "REPLACE" :
	       (tq->flags & TQ_ENQ_DROP_IF_FULL)    ? "DROP" : "WAIT",
	       (tq->flags & TQ_DEQ_EXIT_IF_EMPTY)   ? "EXIT" : "WAIT");
	tq_dbg(tq, " queue: %u/%u (%s)\n", tq->curr_queue_len, tq->max_queue_len,
	       (tq->curr_queue_len >= tq->max_queue_len) ? "full" :
	       (tq->curr_queue_len == 0) ? "empty" : "normal");
	tq_dbg(tq, " pool : %u/%u (empty:%d)\n", tq->curr_pool_count, tq->pool_size,
	       list_empty(&tq->pool_head));
	tq_dbg(tq, " dyn  : %u/%u\n", tq->curr_dynamic_count, mtk_tq_dynamic_cap(tq));
}

void mtk_tq_dump(struct mtk_task_queue *tq)
{
	unsigned long flags;

	if (!tq)
		return;

	spin_lock_irqsave(&tq->lock, flags);
	__mtk_tq_dump(tq);
	spin_unlock_irqrestore(&tq->lock, flags);
}

struct mtk_task_queue *mtk_tq_init(const char *name, unsigned int pool_size,
				   unsigned int queue_len, unsigned int flags,
				   void *create_args,
				   tq_item_data_create_fn create_fn,
				   tq_item_data_destroy_fn destroy_fn)
{
	struct mtk_task_queue *tq;
	struct mtk_task_item *item;
	unsigned int i;

	tq = kzalloc(sizeof(*tq), GFP_KERNEL);
	if (!tq)
		return NULL;

	if (name)
		strscpy(tq->name, name, sizeof(tq->name));
	else
		strscpy(tq->name, "Anonymous", sizeof(tq->name));

	INIT_LIST_HEAD(&tq->queue_head);
	INIT_LIST_HEAD(&tq->pool_head);
	INIT_LIST_HEAD(&tq->in_flight_head);
	spin_lock_init(&tq->lock);
	init_waitqueue_head(&tq->wait_empty);
	init_waitqueue_head(&tq->wait_full);

	tq->flags = flags;
	tq->max_queue_len = queue_len;
	tq->curr_queue_len = 0;
	tq->pool_size = pool_size;
	tq->curr_pool_count = 0;
	tq->curr_dynamic_count = 0;
	tq->id_counter = pool_size;
	tq->create_args = create_args;
	tq->item_data_create = create_fn;
	tq->item_data_destroy = destroy_fn;

	/* Pre-populate resource pool */
	for (i = 0; i < pool_size; i++) {
		item = kzalloc(sizeof(*item), GFP_KERNEL);
		if (!item)
			break;

		if (tq->item_data_create) {
			item->data = tq->item_data_create(tq->create_args);
			if (!item->data) {
				tq_err(tq, "Failed to create item data at index %u\n", i);
				kfree(item);
				break; /* Stop pre-populating if custom init fails */
			}
		}

		item->is_dynamic = false;
		item->tq = tq;
		item->id = i;
		INIT_LIST_HEAD(&item->in_flight_node);
		list_add(&item->node, &tq->pool_head);
		tq->curr_pool_count++;
	}
	__mtk_tq_dump(tq);
	return tq;
}

void mtk_tq_destroy(struct mtk_task_queue *tq)
{
	struct mtk_task_item *item, *next;

	/* Clear the task queue */
	list_for_each_entry_safe(item, next, &tq->queue_head, node) {
		list_del(&item->node);
		if (!list_empty(&item->in_flight_node))
			list_del(&item->in_flight_node);
		if (tq->item_data_destroy)
			tq->item_data_destroy(item->data);
		kfree(item);
	}

	/* Clear the resource pool */
	list_for_each_entry_safe(item, next, &tq->pool_head, node) {
		list_del(&item->node);
		if (tq->item_data_destroy)
			tq->item_data_destroy(item->data);
		kfree(item);
	}

	/* Clear any remaining in-flight items (should be rare; items still held by callers) */
	list_for_each_entry_safe(item, next, &tq->in_flight_head, in_flight_node) {
		list_del(&item->in_flight_node);
		tq_warn(tq, "destroy: in-flight item id=%d leaked by caller\n", item->id);
		if (tq->item_data_destroy)
			tq->item_data_destroy(item->data);
		kfree(item);
	}

	kfree(tq);
}

struct mtk_task_item *mtk_tq_get_src(struct mtk_task_queue *tq)
{
	struct mtk_task_item *item = NULL;
	unsigned long flags;
	int new_id = -1;
	bool need_dynamic = false;
	unsigned int dyn_cap;

	if (!tq)
		return NULL;

	spin_lock_irqsave(&tq->lock, flags);

	if (!list_empty(&tq->pool_head)) {
		item = list_first_entry(&tq->pool_head, struct mtk_task_item, node);
		list_del(&item->node);
		tq->curr_pool_count--;
		/* ID remains stable for pool items */
		/* Track as in-flight: left pool, not yet on queue or returned */
		list_add_tail(&item->in_flight_node, &tq->in_flight_head);
	} else {
		/* Pool empty, prepare to allocate a dynamic item.
		 * Reserve a new id under the lock to keep id_counter consistent.
		 *
		 * Cap the number of dynamic items to avoid unbounded growth when
		 * producer/consumer rates mismatch. When pool_size != 0, the cap
		 * is MAX(5, 2*pool_size). pool_size == 0 means pure dynamic mode
		 * and keeps legacy unlimited behavior.
		 */
		dyn_cap = mtk_tq_dynamic_cap(tq);
		if (tq->curr_dynamic_count >= dyn_cap) {
			tq_err(tq, "Dynamic item cap reached: dyn=%u cap=%u pool=%u/%u q=%u/%u, refuse to alloc\n",
			       tq->curr_dynamic_count, dyn_cap,
			       tq->curr_pool_count, tq->pool_size,
			       tq->curr_queue_len, tq->max_queue_len);
			__mtk_tq_dump(tq);
			spin_unlock_irqrestore(&tq->lock, flags);
			return NULL;
		}

		if (tq->id_counter > 0xFFFFFF)
			tq->id_counter = tq->pool_size + 1;

		new_id = tq->id_counter++;
		/* Reserve the dynamic slot now; will roll back on alloc failure */
		tq->curr_dynamic_count++;
		need_dynamic = true;

		tq_warn(tq, "Pool empty, alloc dynamic id=%d dyn=%u/%u\n",
			new_id, tq->curr_dynamic_count, dyn_cap);
		__mtk_tq_dump(tq);
	}

	spin_unlock_irqrestore(&tq->lock, flags);

	if (need_dynamic) {
		/* Pool empty, allocate temporary object outside the spinlock */
		item = kzalloc(sizeof(*item), GFP_KERNEL);
		if (!item) {
			tq_err(tq, "Failed to allocate dynamic item (pool empty)\n");
			/* Roll back the reserved dynamic slot */
			spin_lock_irqsave(&tq->lock, flags);
			if (tq->curr_dynamic_count > 0)
				tq->curr_dynamic_count--;
			spin_unlock_irqrestore(&tq->lock, flags);
			return NULL;
		}

		item->id = new_id;
		item->is_dynamic = true;
		item->tq = tq;
		INIT_LIST_HEAD(&item->node);
		INIT_LIST_HEAD(&item->in_flight_node);

		if (tq->item_data_create) {
			item->data = tq->item_data_create(tq->create_args);
			if (!item->data) {
				tq_err(tq, "Failed to create dynamic item data\n");
				kfree(item);
				/* Roll back the reserved dynamic slot */
				spin_lock_irqsave(&tq->lock, flags);
				if (tq->curr_dynamic_count > 0)
					tq->curr_dynamic_count--;
				spin_unlock_irqrestore(&tq->lock, flags);
				return NULL;
			}
		}

		/* Track dynamic item as in-flight too */
		spin_lock_irqsave(&tq->lock, flags);
		list_add_tail(&item->in_flight_node, &tq->in_flight_head);
		spin_unlock_irqrestore(&tq->lock, flags);

		tq_warn(tq, "Allocated dynamic item id=%d\n", item->id);
	}

	if (item)
		tq_dbg(tq, "get_src id=%d pool=%u/%u dyn=%u\n",
		       item->id, tq->curr_pool_count, tq->pool_size,
		       tq->curr_dynamic_count);

	return item;
}

static void __mtk_tq_put_src(struct mtk_task_queue *tq, struct mtk_task_item *item, bool *should_free)
{
	/* Item is leaving in-flight state (returning to pool or being freed) */
	if (!list_empty(&item->in_flight_node))
		list_del_init(&item->in_flight_node);

	if (!item->is_dynamic && tq->curr_pool_count < tq->pool_size) {
		/* Return item to the resource pool */
		list_add(&item->node, &tq->pool_head);
		tq->curr_pool_count++;
		*should_free = false;
	} else {
		/* Pool full or dynamic item, mark for freeing */
		if (item->is_dynamic && tq->curr_dynamic_count > 0)
			tq->curr_dynamic_count--;
		*should_free = true;
	}
	tq_dbg(tq, "put_src id=%d pool=%u/%u dyn=%u\n",
	       item->id, tq->curr_pool_count, tq->pool_size, tq->curr_dynamic_count);
}

void mtk_tq_put_src(struct mtk_task_item *item)
{
	struct mtk_task_queue *tq;
	unsigned long flags;
	bool should_free = false;

	if (!item)
		return;

	tq = item->tq;

	spin_lock_irqsave(&tq->lock, flags);
	__mtk_tq_put_src(tq, item, &should_free);
	spin_unlock_irqrestore(&tq->lock, flags);

	if (should_free) {
		if (tq->item_data_destroy)
			tq->item_data_destroy(item->data);
		kfree(item);
	}
}

int mtk_tq_enqueue(struct mtk_task_item *item)
{
	struct mtk_task_queue *tq;
	unsigned long flags;
	int ret = 0;
	struct mtk_task_item *replaced_item = NULL;
	bool should_free = false;

	if (!item) {
		tq_err(NULL, "Attempted to enqueue a NULL item\n");
		return -EINVAL;
	}

	tq = item->tq;
	spin_lock_irqsave(&tq->lock, flags);

	/* Handle full queue scenarios based on flags */
	if (tq->curr_queue_len >= tq->max_queue_len) {
		if (tq->flags & TQ_ENQ_REPLACE_IF_FULL) {
			/* Strategy 1: Replace Tail (newest in FIFO, oldest in LIFO) */
			if (!list_empty(&tq->queue_head)) {
				replaced_item = list_last_entry(&tq->queue_head, struct mtk_task_item, node);
				list_del(&replaced_item->node);
				tq->curr_queue_len--;
				tq_dbg(tq, "Queue full: replacing tail item (len=%u)\n", tq->curr_queue_len + 1);
				__mtk_tq_put_src(tq, replaced_item, &should_free);
			}
		} else if (tq->flags & TQ_ENQ_DROP_IF_FULL) {
			/* Strategy 2: Drop current item */
			spin_unlock_irqrestore(&tq->lock, flags);
			tq_dbg(tq, "Queue full: dropping item (len=%u)\n", tq->max_queue_len);
			return -EBUSY;
		} else {
			/* Strategy 3: Wait for space (Default behavior) */
			while (tq->curr_queue_len >= tq->max_queue_len) {
				spin_unlock_irqrestore(&tq->lock, flags);
				ret = wait_event_interruptible(tq->wait_full,
							       tq->curr_queue_len < tq->max_queue_len);
				if (ret) {
					tq_dbg(tq, "Enqueue wait interrupted, ret=%d\n", ret);
					return ret; /* Interrupted by signal */
				}
				spin_lock_irqsave(&tq->lock, flags);
			}
		}
	}

	/* Item is now on queue, no longer in-flight */
	if (!list_empty(&item->in_flight_node))
		list_del_init(&item->in_flight_node);

	/* Insert based on policy: FIFO (tail) or LIFO (head) */
	if (tq->flags & TQ_LIFO)
		list_add(&item->node, &tq->queue_head);
	else
		list_add_tail(&item->node, &tq->queue_head);

	tq->curr_queue_len++;

	tq_dbg(tq, "enqueue id=%d q=%u/%u pool=%u/%u\n",
	       item->id, tq->curr_queue_len, tq->max_queue_len,
	       tq->curr_pool_count, tq->pool_size);

	spin_unlock_irqrestore(&tq->lock, flags);

	/* Wake up consumers outside the lock */
	wake_up_interruptible(&tq->wait_empty);

	/* Safely release the replaced item outside the critical section */
	if (replaced_item && should_free) {
		if (tq->item_data_destroy)
			tq->item_data_destroy(replaced_item->data);
		kfree(replaced_item);
	}

	return 0;
}

struct mtk_task_item *mtk_tq_dequeue(struct mtk_task_queue *tq)
{
	struct mtk_task_item *item = NULL;
	unsigned long flags;
	int ret;

	spin_lock_irqsave(&tq->lock, flags);

	/* Wait until tasks are available */
	while (list_empty(&tq->queue_head)) {
		if (tq->flags & TQ_DEQ_EXIT_IF_EMPTY) {
			spin_unlock_irqrestore(&tq->lock, flags);
			return NULL;
		}

		spin_unlock_irqrestore(&tq->lock, flags);
		ret = wait_event_interruptible(tq->wait_empty, !list_empty(&tq->queue_head));
		if (ret) {
			tq_dbg(tq, "Dequeue wait interrupted, ret=%d\n", ret);
			return NULL;
		}
		spin_lock_irqsave(&tq->lock, flags);
	}

	/* Always dequeue from head; order is determined at enqueue */
	item = list_first_entry(&tq->queue_head, struct mtk_task_item, node);
	list_del(&item->node);
	tq->curr_queue_len--;

	/* Track as in-flight: left queue, handed to caller until put_src */
	list_add_tail(&item->in_flight_node, &tq->in_flight_head);

	tq_dbg(tq, "dequeue id=%d q=%u/%u pool=%u/%u\n",
	       item->id, tq->curr_queue_len, tq->max_queue_len,
	       tq->curr_pool_count, tq->pool_size);

	spin_unlock_irqrestore(&tq->lock, flags);

	/* Wake up producers waiting for space outside the lock */
	wake_up_interruptible(&tq->wait_full);

	return item;
}

void *mtk_tq_get_data(struct mtk_task_item *item)
{
	return item ? item->data : NULL;
}

int mtk_tq_item_get_id(struct mtk_task_item *item)
{
	return item ? item->id : -1;
}
