// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include <linux/ktime.h>
#include <linux/mutex.h>
#include "ged_mali_event.h"

/* Mutex for protecting callback lists and event info structures */
static DEFINE_MUTEX(ged_mali_event_callback_lock);

/* Callback function lists */
static fence_timeout_notify_callback fence_timeout_notify_callback_list[MAX_CALLBACK_NUM];
static gpu_reset_done_notify_callback gpu_reset_done_notify_callback_list[MAX_CALLBACK_NUM];
static worker_event_notify_callback worker_event_notify_callback_list[MAX_CALLBACK_NUM];

/* Event information structures */
static struct ged_mali_event_info ged_mali_event_info;
static struct ged_mali_worker_event_info ged_mali_worker_event_info;

/*
 * Array indices using atomic_t for thread-safe access
 * These indices are used in both locked and nolock contexts to prevent race conditions
 */
static atomic_t cs_error_info_idx;
static atomic_t device_lost_info_idx;
static atomic_t gpu_reset_info_idx;

/* Power mode flag using atomic_t for thread-safe access */
static atomic_t pmode_flag;

/*
 * Initialize GED Mali event system
 * This function should be called during module initialization
 */
void ged_mali_event_init(void)
{
	int i = 0;

	mutex_lock(&ged_mali_event_callback_lock);

	/* Initialize atomic indices to zero */
	atomic_set(&cs_error_info_idx, 0);
	atomic_set(&device_lost_info_idx, 0);
	atomic_set(&gpu_reset_info_idx, 0);

	/* Clear all event data structures */
	memset(&ged_mali_event_info, 0, sizeof(struct ged_mali_event_info));
	memset(&ged_mali_worker_event_info, 0, sizeof(struct ged_mali_worker_event_info));

	/* Initialize all callback lists to NULL */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		fence_timeout_notify_callback_list[i] = NULL;
		gpu_reset_done_notify_callback_list[i] = NULL;
		worker_event_notify_callback_list[i] = NULL;
	}

	mutex_unlock(&ged_mali_event_callback_lock);
}
EXPORT_SYMBOL(ged_mali_event_init);

/*
 * Update CS error information without mutex lock
 * NOTE: This function is designed to be called from interrupt context with spinlock held.
 * Uses atomic operations for index management to prevent race conditions.
 * The caller MUST ensure proper synchronization for the data array access.
 */
void ged_mali_event_update_cs_error_nolock(pid_t pid, u8 handle, u32 csg_nr, s8 csi_index, u32 cs_fatal_type,
	u32 cs_fatal_data, u64 cs_fatal_info_data)
{
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };
	int idx;

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	/* Atomically get current index and check bounds */
	idx = atomic_read(&cs_error_info_idx);
	if (idx < 0 || idx >= MAX_RECORD_DATA)
		return;

	/* Write error information to the array */
	ged_mali_event_info.cs_error_info_array[idx].pid = pid;
	ged_mali_event_info.cs_error_info_array[idx].ts = timestamp;
	ged_mali_event_info.cs_error_info_array[idx].group_handle = handle;
	ged_mali_event_info.cs_error_info_array[idx].csg_nr = csg_nr;
	ged_mali_event_info.cs_error_info_array[idx].csi_index = csi_index;
	ged_mali_event_info.cs_error_info_array[idx].cs_fatal_type = cs_fatal_type;
	ged_mali_event_info.cs_error_info_array[idx].cs_fatal_data = cs_fatal_data;
	ged_mali_event_info.cs_error_info_array[idx].cs_fatal_info_data = cs_fatal_info_data;

	/* Atomically increment index with wrap-around */
	atomic_set(&cs_error_info_idx, (idx + 1) % MAX_RECORD_DATA);
}
EXPORT_SYMBOL(ged_mali_event_update_cs_error_nolock);

/*
 * Update device lost information with mutex protection
 * This function is safe to call from any context
 */
void ged_mali_event_update_device_lost(uint32_t reason)
{
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };
	int idx;

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	mutex_lock(&ged_mali_event_callback_lock);

	/* Atomically get current index and check bounds */
	idx = atomic_read(&device_lost_info_idx);
	if (idx < 0 || idx >= MAX_RECORD_DATA) {
		mutex_unlock(&ged_mali_event_callback_lock);
		return;
	}

	/* Write device lost information to the array */
	ged_mali_event_info.device_lost_info_array[idx].ts = timestamp;
	ged_mali_event_info.device_lost_info_array[idx].reason = reason;

	/* Atomically increment index with wrap-around */
	atomic_set(&device_lost_info_idx, (idx + 1) % MAX_RECORD_DATA);

	mutex_unlock(&ged_mali_event_callback_lock);
}
EXPORT_SYMBOL(ged_mali_event_update_device_lost);

/*
 * Update device lost information without mutex lock
 * NOTE: This function is designed to be called from interrupt context with spinlock held.
 * Uses atomic operations for index management to prevent race conditions.
 * The caller MUST ensure proper synchronization for the data array access.
 */
void ged_mali_event_update_device_lost_nolock(uint32_t reason)
{
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };
	int idx;

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	/* Atomically get current index and check bounds */
	idx = atomic_read(&device_lost_info_idx);
	if (idx < 0 || idx >= MAX_RECORD_DATA)
		return;

	/* Write device lost information to the array */
	ged_mali_event_info.device_lost_info_array[idx].ts = timestamp;
	ged_mali_event_info.device_lost_info_array[idx].reason = reason;

	/* Atomically increment index with wrap-around */
	atomic_set(&device_lost_info_idx, (idx + 1) % MAX_RECORD_DATA);
}
EXPORT_SYMBOL(ged_mali_event_update_device_lost_nolock);

/*
 * Update GPU reset information with mutex protection
 * This function is safe to call from any context
 */
void ged_mali_event_update_gpu_reset(uint32_t reason)
{
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };
	int idx;

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	mutex_lock(&ged_mali_event_callback_lock);

	/* Atomically get current index and check bounds */
	idx = atomic_read(&gpu_reset_info_idx);
	if (idx < 0 || idx >= MAX_RECORD_DATA) {
		mutex_unlock(&ged_mali_event_callback_lock);
		return;
	}

	/* Write GPU reset information to the array */
	ged_mali_event_info.gpu_reset_info_array[idx].ts = timestamp;
	ged_mali_event_info.gpu_reset_info_array[idx].reason = reason;

	/* Atomically increment index with wrap-around */
	atomic_set(&gpu_reset_info_idx, (idx + 1) % MAX_RECORD_DATA);

	mutex_unlock(&ged_mali_event_callback_lock);
}
EXPORT_SYMBOL(ged_mali_event_update_gpu_reset);

/*
 * Update GPU reset information without mutex lock
 * NOTE: This function is designed to be called from interrupt context with spinlock held.
 * Uses atomic operations for index management to prevent race conditions.
 * The caller MUST ensure proper synchronization for the data array access.
 */
void ged_mali_event_update_gpu_reset_nolock(uint32_t reason)
{
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };
	int idx;

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	/* Atomically get current index and check bounds */
	idx = atomic_read(&gpu_reset_info_idx);
	if (idx < 0 || idx >= MAX_RECORD_DATA)
		return;

	/* Write GPU reset information to the array */
	ged_mali_event_info.gpu_reset_info_array[idx].ts = timestamp;
	ged_mali_event_info.gpu_reset_info_array[idx].reason = reason;

	/* Atomically increment index with wrap-around */
	atomic_set(&gpu_reset_info_idx, (idx + 1) % MAX_RECORD_DATA);
}
EXPORT_SYMBOL(ged_mali_event_update_gpu_reset_nolock);

/*
 * Update power mode flag using atomic operation
 * This function is thread-safe and can be called from any context
 */
void ged_mali_event_update_pmode_flag(bool flag)
{
	atomic_set(&pmode_flag, flag ? 1 : 0);
}
EXPORT_SYMBOL(ged_mali_event_update_pmode_flag);

/*
 * Update power mode flag without additional lock (atomic operation)
 * This function is thread-safe and can be called from any context
 * Functionally identical to ged_mali_event_update_pmode_flag
 */
void ged_mali_event_update_pmode_flag_nolock(bool flag)
{
	atomic_set(&pmode_flag, flag ? 1 : 0);
}
EXPORT_SYMBOL(ged_mali_event_update_pmode_flag_nolock);

/*
 * Notify fence timeout event to all registered callbacks
 * Returns 1 if at least one callback was invoked, 0 otherwise
 */
int ged_mali_event_notify_fence_timeout_event(int pid, uint32_t fenceType, uint32_t fenceTimeoutSec)
{
	int i = 0;
	int ret = 0;
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	mutex_lock(&ged_mali_event_callback_lock);

	/* Update fence timeout information */
	ged_mali_event_info.fenceType = fenceType;
	ged_mali_event_info.fenceTimeoutSec = fenceTimeoutSec;
	ged_mali_event_info.pmode_flag = atomic_read(&pmode_flag);

	/* Invoke all registered callbacks */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (fence_timeout_notify_callback_list[i]) {
			fence_timeout_notify_callback_list[i](pid, (void *)(&ged_mali_event_info), timestamp);
			ret = 1;
		}
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_event_notify_fence_timeout_event);

/*
 * Register a fence timeout callback function
 * Returns 0 on success, -ENOMEM if callback list is full
 * If the callback is already registered, returns 0 without adding it again
 */
int ged_mali_event_register_fence_timeout_callback(fence_timeout_notify_callback func_cb)
{
	int i = 0;
	int empty_idx = -1;
	int ret = 0;

	mutex_lock(&ged_mali_event_callback_lock);

	/* Check if callback already exists or find empty slot */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (fence_timeout_notify_callback_list[i] == func_cb)
			break;
		if (fence_timeout_notify_callback_list[i] == NULL && empty_idx == -1)
			empty_idx = i;
	}

	/* If not found, register in empty slot */
	if (i >= MAX_CALLBACK_NUM) {
		if (empty_idx < 0 || empty_idx >= MAX_CALLBACK_NUM)
			ret = -ENOMEM;
		else
			fence_timeout_notify_callback_list[empty_idx] = func_cb;
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_event_register_fence_timeout_callback);

/*
 * Unregister a fence timeout callback function
 * Returns 0 on success, -ESPIPE if callback was not found
 */
int ged_mali_event_unregister_fence_timeout_callback(fence_timeout_notify_callback func_cb)
{
	int i = 0;
	int ret = -ESPIPE;

	mutex_lock(&ged_mali_event_callback_lock);

	/* Find and remove the callback */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (fence_timeout_notify_callback_list[i] == func_cb) {
			fence_timeout_notify_callback_list[i] = NULL;
			ret = 0;
			break;
		}
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_event_unregister_fence_timeout_callback);

/*
 * Notify GPU reset done event to all registered callbacks
 * Returns 1 if at least one callback was invoked, 0 otherwise
 */
int ged_mali_event_notify_gpu_reset_done(void)
{
	int i = 0;
	int ret = 0;
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	mutex_lock(&ged_mali_event_callback_lock);

	/* Invoke all registered callbacks */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (gpu_reset_done_notify_callback_list[i]) {
			gpu_reset_done_notify_callback_list[i](timestamp);
			ret = 1;
		}
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_event_notify_gpu_reset_done);

/*
 * Register a GPU reset done callback function
 * Returns 0 on success, -ENOMEM if callback list is full
 * If the callback is already registered, returns 0 without adding it again
 */
int ged_mali_event_register_gpu_reset_done_callback(gpu_reset_done_notify_callback func_cb)
{
	int i = 0;
	int empty_idx = -1;
	int ret = 0;

	mutex_lock(&ged_mali_event_callback_lock);

	/* Check if callback already exists or find empty slot */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (gpu_reset_done_notify_callback_list[i] == func_cb)
			break;
		if (gpu_reset_done_notify_callback_list[i] == NULL && empty_idx == -1)
			empty_idx = i;
	}

	/* If not found, register in empty slot */
	if (i >= MAX_CALLBACK_NUM) {
		if (empty_idx < 0 || empty_idx >= MAX_CALLBACK_NUM)
			ret = -ENOMEM;
		else
			gpu_reset_done_notify_callback_list[empty_idx] = func_cb;
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_event_register_gpu_reset_done_callback);

/*
 * Unregister a GPU reset done callback function
 * Returns 0 on success, -ESPIPE if callback was not found
 */
int ged_mali_event_unregister_gpu_reset_done_callback(gpu_reset_done_notify_callback func_cb)
{
	int i = 0;
	int ret = -ESPIPE;

	mutex_lock(&ged_mali_event_callback_lock);

	/* Find and remove the callback */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (gpu_reset_done_notify_callback_list[i] == func_cb) {
			gpu_reset_done_notify_callback_list[i] = NULL;
			ret = 0;
			break;
		}
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_event_unregister_gpu_reset_done_callback);

/*
 * Notify worker event to all registered callbacks
 * Parameters:
 *   pid: Process ID
 *   workerType: Type of worker
 *   exec_duration: Execution duration
 *   meta_data: Pointer to metadata array
 *   meta_data_len: Length of metadata array
 * Returns 1 if at least one callback was invoked, 0 otherwise
 */
int ged_mali_worker_event_notify_callback(int pid, uint32_t workerType, u64 exec_duration,
	void* meta_data, int meta_data_len)
{
	int i = 0;
	int ret = 0;
	unsigned long long timestamp = 0;
	struct timespec64 tv = { 0 };

	ktime_get_real_ts64(&tv);

	timestamp = (tv.tv_sec*1000) + (tv.tv_nsec/1000000);

	mutex_lock(&ged_mali_event_callback_lock);

	/* Update worker event information */
	ged_mali_worker_event_info.pid = pid;
	ged_mali_worker_event_info.workerType = workerType;
	ged_mali_worker_event_info.exec_duration = exec_duration;

	/* Copy metadata if provided, otherwise clear */
	if (meta_data != NULL) {
		for (i = 0; i < MAX_META_DATA_NUM; i++) {
			if (i < meta_data_len) {
				ged_mali_worker_event_info.meta_data[i] = ((u32*)meta_data)[i];
			} else {
				ged_mali_worker_event_info.meta_data[i] = 0;
			}
		}
	}

	/* Invoke all registered callbacks */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (worker_event_notify_callback_list[i]) {
			worker_event_notify_callback_list[i]((void *)(&ged_mali_worker_event_info), timestamp);
			ret = 1;
		}
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_worker_event_notify_callback);

/*
 * Register a worker event callback function
 * Returns 0 on success, -ENOMEM if callback list is full
 * If the callback is already registered, returns 0 without adding it again
 */
int ged_mali_worker_event_register_callback(worker_event_notify_callback func_cb)
{
	int i = 0;
	int empty_idx = -1;
	int ret = 0;

	mutex_lock(&ged_mali_event_callback_lock);

	/* Check if callback already exists or find empty slot */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (worker_event_notify_callback_list[i] == func_cb)
			break;
		if (worker_event_notify_callback_list[i] == NULL && empty_idx == -1)
			empty_idx = i;
	}

	/* If not found, register in empty slot */
	if (i >= MAX_CALLBACK_NUM) {
		if (empty_idx < 0 || empty_idx >= MAX_CALLBACK_NUM)
			ret = -ENOMEM;
		else
			worker_event_notify_callback_list[empty_idx] = func_cb;
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_worker_event_register_callback);

/*
 * Unregister a worker event callback function
 * Returns 0 on success, -ESPIPE if callback was not found
 */
int ged_mali_worker_event_unregister_callback(worker_event_notify_callback func_cb)
{
	int i = 0;
	int ret = -ESPIPE;

	mutex_lock(&ged_mali_event_callback_lock);

	/* Find and remove the callback */
	for (i = 0; i < MAX_CALLBACK_NUM; i++) {
		if (worker_event_notify_callback_list[i] == func_cb) {
			worker_event_notify_callback_list[i] = NULL;
			ret = 0;
			break;
		}
	}

	mutex_unlock(&ged_mali_event_callback_lock);
	return ret;
}
EXPORT_SYMBOL(ged_mali_worker_event_unregister_callback);


