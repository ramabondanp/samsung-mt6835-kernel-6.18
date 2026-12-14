/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */
#ifndef _MTK_TASK_QUEUE_H_
#define _MTK_TASK_QUEUE_H_

#include <linux/list.h>
#include <linux/wait.h>
#include <linux/spinlock.h>
#include <linux/slab.h>
#include <linux/types.h>
#include <linux/errno.h>

/* Queue configuration flags */
#define TQ_FIFO             (0 << 0)
#define TQ_LIFO             (1 << 0)    /* Default is FIFO; set this bit for LIFO */

/* Enqueue (Producer) behavior when queue is full */
#define TQ_ENQ_WAIT_IF_FULL (0 << 1)
#define TQ_ENQ_DROP_IF_FULL (1 << 1)    /* Drop task if queue is full; default is to wait */
#define TQ_ENQ_REPLACE_IF_FULL (1 << 3) /* Replace the tail item if queue is full */

/* Dequeue (Consumer) behavior when queue is empty */
#define TQ_DEQ_WAIT_IF_EMPTY (0 << 2)
#define TQ_DEQ_EXIT_IF_EMPTY (1 << 2)    /* Return NULL if queue is empty; default is to wait */

/* Pool exhaustion behavior on get_src (only meaningful when pool_size != 0) */
/* Default: do NOT allocate dynamic items when pool is empty (cap = 0). */
/* Set this bit to allow dynamic allocation up to MAX(5, 2*pool_size).   */
#define TQ_ENQ_ALLOC_IF_POOL_EMPTY (1 << 4)

/**
 * Example callback implementations for an unsigned int payload:
 *
 * void *my_item_create(void) {
 *     unsigned int *val = kmalloc(sizeof(unsigned int), GFP_KERNEL);
 *     if (!val) return NULL;
 *     *val = 0;
 *     return val;
 * }
 *
 * void my_item_destroy(void *data) {
 *     kfree(data);
 * }
 */
typedef void *(*tq_item_data_create_fn)(void *args);
typedef void (*tq_item_data_destroy_fn)(void *data);

struct mtk_task_item;
struct mtk_task_queue;

/**
 * mtk_tq_init - Initialize the task queue and resource pool
 */
struct mtk_task_queue *mtk_tq_init(const char *name, unsigned int pool_size, unsigned int queue_len,
	unsigned int flags, void *create_args, tq_item_data_create_fn create_fn, tq_item_data_destroy_fn destroy_fn);

/**
 * mtk_tq_destroy - Destroy the queue and free all resources
 */
void mtk_tq_destroy(struct mtk_task_queue *tq);

/**
 * mtk_tq_get_src - Retrieve a blank task object from the pool
 */
struct mtk_task_item *mtk_tq_get_src(struct mtk_task_queue *tq);

/**
 * mtk_tq_put_src - Return a resource to the pool or free it
 */
void mtk_tq_put_src(struct mtk_task_item *item);

/**
 * mtk_tq_enqueue - Enqueue a task
 * @item: task item from mtk_tq_get_src
 *
 * Returns 0 on success, or a negative error code.
 * NOTE: If this returns an error (e.g., -EBUSY or -ERESTARTSYS), the ownership
 * of 'item' remains with the caller. The caller MUST call mtk_tq_put_src()
 * to free or return the item to the pool.
 */
int mtk_tq_enqueue(struct mtk_task_item *item);

/**
 * mtk_tq_dequeue - Dequeue a task
 */
struct mtk_task_item *mtk_tq_dequeue(struct mtk_task_queue *tq);

/**
 * mtk_tq_get_data - Get the data pointer from a task item
 */
void *mtk_tq_get_data(struct mtk_task_item *item);

/**
 * mtk_tq_dump - Dump task queue basic information
 * @tq: task queue handle
 */
void mtk_tq_dump(struct mtk_task_queue *tq);

int mtk_tq_item_get_id(struct mtk_task_item *item);

#endif /* _MTK_TASK_QUEUE_H_ */
