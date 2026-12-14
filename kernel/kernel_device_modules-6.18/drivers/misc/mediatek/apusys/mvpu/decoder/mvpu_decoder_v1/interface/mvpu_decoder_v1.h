/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MVPU_DECODER_V1_H
#define __MVPU_DECODER_V1_H

#if __KERNEL__
#include <linux/types.h>
#else
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum MVPU_DECODER_VERSION {
	MVPU_DECODER_VERSION_UNKNOWN = 0,
	MVPU_DECODER_VERSION_MVPU30, // 6993
	MVPU_DECODER_VERSION_MVPU31_SWRGO, // 6993
	MVPU_DECODER_VERSION_MVPU31, // 6995
};

struct device;

struct mvpu_decoder_config {
	struct device *dev;
	enum MVPU_DECODER_VERSION decoder_version;
};

/* invisable handle */
struct mvpu_decoder;
struct mvpu_decoder_pattern;
struct mvpu_decoder_job;

/* info structure forward declare */
struct mvpu_decoder_pattern_view;
struct mvpu_decoder_system_buffer_info_set;
struct mvpu_decoder_argument_update_info_set;

struct mvpu_decoder_ops {
	struct mvpu_decoder *(*create_decoder)(void);
	void (*free_decoder)(struct mvpu_decoder *decoder);

	struct mvpu_decoder_pattern *(*create_pattern)(
		struct mvpu_decoder *decoder, const uint8_t *bin,
		uint64_t size);
	void (*free_pattern)(struct mvpu_decoder_pattern *pattern);
	int (*get_pattern_view)(
		struct mvpu_decoder_pattern *pattern,
		struct mvpu_decoder_pattern_view *out_pattern_view);

	int (*create_job)(struct mvpu_decoder_pattern *pattern,
			  const struct mvpu_decoder_system_buffer_info_set
				  *request_info_set,
			  struct mvpu_decoder_job **out_job);
	void (*free_job)(struct mvpu_decoder_job *job);
	int (*update_argument)(struct mvpu_decoder_job *job,
			       const struct mvpu_decoder_argument_update_info_set
				       *argument_update_info_set);
};

const struct mvpu_decoder_ops *
mvpu_decoder_get_ops_v1(struct mvpu_decoder_config *config);

/* info structure */
struct mvpu_decoder_system_buffer_requirement {
	size_t buffer_id;
	size_t name_len;
	const char *name;
	size_t size;
	size_t align;
};

enum mvpu_decoder_argument_type {
	MVPU_DECODER_ARGUMENT_TYPE_IO_BUFFER = 1,
	MVPU_DECODER_ARGUMENT_TYPE_KERNEL_ARGUMENT,
};

struct mvpu_decoder_argument_info {
	size_t argument_id;
	size_t name_len;
	const char *name;
	size_t size;
	enum mvpu_decoder_argument_type
		argument_type; /* MVPU_DECODER_ARGUMENT_TYPE_* */
};

struct mvpu_decoder_pattern_view {
	size_t system_buffer_requirement_num;
	const struct mvpu_decoder_system_buffer_requirement
		*system_buffer_requirement_v;

	size_t argument_num;
	const struct mvpu_decoder_argument_info *argument_info_v;
};

typedef uint64_t mvpu_decoder_iova;

struct mvpu_decoder_memory {
	size_t size;
	void *kva; /* cpu kernel VA */
	mvpu_decoder_iova iova; /* device IOVA */
};

struct mvpu_decoder_argument_value {
	size_t size;
	const void *value_addr;
};

struct mvpu_decoder_system_buffer_info {
	size_t buffer_id;
	struct mvpu_decoder_memory res;
};

struct mvpu_decoder_system_buffer_info_set {
	size_t system_buffer_info_cnt;
	const struct mvpu_decoder_system_buffer_info *system_buffer_info_v;
};

struct mvpu_decoder_argument_update_info {
	size_t argument_id;
	/* data content:
	 * IO_BUFFER: struct mvpu_decoder_memory*
	 * KERNEL_ARGUMENT: struct mvpu_decoder_argument_value*
	 */
	const void *data;
};

struct mvpu_decoder_argument_update_info_set {
	size_t argument_update_info_cnt;
	struct mvpu_decoder_argument_update_info *argument_update_info_v;
};

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* __MVPU_DECODER_V1_H */
