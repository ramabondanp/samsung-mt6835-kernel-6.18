/* SPDX-License-Identifier: GPL-2.0
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MVPU_DECODER_V1_INTERNAL_H
#define __MVPU_DECODER_V1_INTERNAL_H

#include "mvpu_plat.h"
#include "mvpu_decoder_v1.h"
#include "mvpu_decoder_v1_osal.h"

/* global */
struct mvpu_decoder_global {
	struct device *d; /* log */
	enum MVPU_DECODER_VERSION decoder_version;
};

static struct mvpu_decoder_global mvpu_decoder_global;

/* errorno */
#define MVPU_DECODER_ERR_NO_MEM -1
#define MVPU_DECODER_ERR_EINVAL -2
#define MVPU_DECODER_ERR_NOT_AVAILABLE -3
#define MVPU_DECODER_ERR_INVALID_BINARY -4

#define MVPU_DECODER_LOG_INFO(format, args...)                      \
	mvpu_log_info(format, ##args)

#define MVPU_DECODER_LOG_ERROR(format, args...)                     \
	mvpu_log_err("%s:%d: " format, __func__, __LINE__, ##args)

#define MVPU_DECODER_LOG_DBG(format, args...)                       \
	do {                                                            \
		if (mvpu_drv_loglv >= MVPU_LOG_DBG)                         \
			mvpu_log_dbg(format, ##args);                           \
	} while (0)

static inline uint32_t version_header_size(void)
{
	return 16;
};

static inline uint32_t section_header_size(void)
{
	return 16;
};

struct mvpu_decoder_version {
	uint32_t major_version;
	uint32_t minor_version;
	uint32_t revision_version;
	uint32_t build_version;
};

struct mvpu_decoder_v1 {
	bool (*is_compatable)(struct mvpu_decoder_version *pattern_version);
};

struct mvpu_decoder_pattern_v1 {
	const uint8_t *bin;
	uint64_t size;
	struct mvpu_decoder_version pattern_version;

	/* <uint64_t, struct buffer_requirement_priv*> */
	size_t system_buffer_requirement_num;
	struct mvpu_decoder_map *buffer_id_to_buffer_requirement_priv;

	/* <uint64_t, struct argument_info_priv*> */
	size_t argument_info_num;
	struct mvpu_decoder_map *argument_id_to_argument_info_priv;

	struct mvpu_decoder_pattern_view_internal *pattern_view;
};

struct mvpu_decoder_pattern_view_internal {
	size_t system_buffer_requirement_num;
	struct mvpu_decoder_system_buffer_requirement
		*system_buffer_requirement_v;

	size_t argument_num;
	struct mvpu_decoder_argument_info *argument_info_v;
};

static void
free_pattern_view(struct mvpu_decoder_pattern_view_internal *pattern_view);

struct mvpu_decoder_job_v1 {
	struct mvpu_decoder_pattern_v1 *pattern;
	/* <uint64_t, struct mvpu_decoder_memory*> */
	struct mvpu_decoder_map *buffer_id_to_memory_instance;
};

static void free_job(struct mvpu_decoder_job *job);

/* ------ to construct pattern from binary sections ------ */
/* header */
struct section_header {
	size_t id;
	size_t size;
	size_t item_count;
	const uint8_t *section;
};

enum section_type {
	CONTENT_TABLE_SECTION = 0,
	BUFFER_INFO_SECTION = 1,
	BUFFER_NAME_SECTION = 2,
	REPLACE_INFO_SECTION = 3,
	KERNEL_ARGINFO_SECTION = 4,
	KERNEL_ARG_PROPERTY_SECTION = 5,
	PARAM_SECTION = 7,
	BUFFER_DATA_SECTION = 9,
	PATTERN_INFO_SECTION = 12,
	BUFFER_INFO_EXT_SECTION = 13,
	REPLACE_INFO_NBIT_SECTION = 14,
};

struct section {
	const struct section_header *header; /* view */
	enum section_type type;
	const uint8_t *section_bin; /* view */
};

enum buffer_type {
	UNKNOWN_BUFFER = 0,
	SYSTEM_BUFFER = 1,
	USER_IO_BUFFER,
};

struct buffer_info {
	size_t buffer_id;
	size_t init_data_offset;
	enum buffer_type buffer_type;
	size_t size;
	bool need_init;
};

struct buffer_name_info {
	size_t size;
	uint32_t attribute;
	size_t name_len;
	const char *name_view;
};

struct buffer_replace_rule {
	size_t site_buffer_id;
	size_t ref_buffer_offset;
	size_t site_offset;
	uint8_t ref_start_bit;
	uint8_t site_start_bit;
	uint8_t bit_length;
};

struct replace_info_nbit {
	size_t ref_buffer_id;
	size_t ref_buffer_offset;
	size_t replace_rule_num;
	struct buffer_replace_rule *
		replace_rules; /* the owner ship would be transferred to buffer_requirement_priv */
	size_t replace_rule_index; /* temp var for creation proccess */
};

static void free_replace_info_nbit(void *p);

struct buffer_info_ext {
	size_t support_bit;
	size_t alignment_constraint;
};

struct kernel_replace_rule {
	size_t argument_value_offset;
	size_t site_buffer_id;
	size_t site_buffer_offset;
	size_t replace_size;
};

struct kernel_arg_property {
	size_t buffer_id;
	size_t arg_size;
	size_t arg_id;
	size_t name_len;
	const char *name_view;
	size_t replace_rule_num;
	struct kernel_replace_rule *replace_rules;
};

struct buffer_requirement_priv {
	size_t buffer_id;
	size_t size;
	size_t name_len;
	const char *name_view;
	size_t support_bit;
	size_t alignment_constraint;
	bool need_init;
	const uint8_t *init_data_view;
	size_t replace_rule_num;
	struct buffer_replace_rule *
		replace_rules; /* the owner ship is transferred from replace_info_nbit */
};

static void free_buffer_requirement_priv(void *p);

struct kernel_argument_value_priv {
	size_t size;
	size_t name_len;
	const char *name_view;
	size_t replace_rule_num;
	struct kernel_replace_rule *
		replace_rules; /* the owner ship is transferred from kernel_arg_property */
};

struct argument_info_priv {
	enum mvpu_decoder_argument_type type;

	union argument_info { /* get the owner ship of replace_rules from replace_info_nbit, kernel_arg_property */
		struct buffer_requirement_priv memory_info;
		struct kernel_argument_value_priv kernel_argument_value_info;
	} info;
};

static inline void mvpu_free_argument_info_priv(void *p)
{
	if (!p)
		return;

	struct argument_info_priv *argument_info_priv =
		(struct argument_info_priv *)p;

	switch (argument_info_priv->type) {
	case MVPU_DECODER_ARGUMENT_TYPE_IO_BUFFER:
		mvpu_free(argument_info_priv->info.memory_info.replace_rules);
		mvpu_free(argument_info_priv);
		break;
	case MVPU_DECODER_ARGUMENT_TYPE_KERNEL_ARGUMENT:
		mvpu_free(argument_info_priv->info.kernel_argument_value_info
				  .replace_rules);
		mvpu_free(argument_info_priv);
		break;
	}
};

struct decode_temp_data {
	const uint8_t *bin; /* view */
	const uint8_t *header; /* view */
	const uint8_t *end; /* view */

	/* list of section_header */
	struct mvpu_decoder_list *header_list;

	/* buffer summary table */
	size_t buffer_info_num;
	struct buffer_info *buffer_info;

	/* <uint64_t, struct buffer_name_info*> */
	struct mvpu_decoder_map *buffer_id_to_name;
	size_t buffer_name_num;

	/* <uint64_t, struct replace_info_nbit*> */
	struct mvpu_decoder_map *buffer_id_to_replace_info;
	size_t replace_info_num;

	const uint8_t *init_data_view;

	/* <uint64_t, struct buffer_info_ext*> */
	struct mvpu_decoder_map *buffer_id_to_info_ext;
	size_t info_ext_num;

	size_t kernel_arg_property_num;
	struct kernel_arg_property *kernel_arg_property;

	/* ------ output to mvpu_decoder_pattern_v1 ------ */
	/* <uint64_t, struct buffer_requirement_priv*> */
	size_t system_buffer_requirement_num;
	struct mvpu_decoder_map *buffer_id_to_buffer_requirement_priv;

	/* <uint64_t, struct argument_info_priv*> */
	size_t argument_info_num;
	struct mvpu_decoder_map *argument_id_to_argument_info_priv;

	struct mvpu_decoder_pattern_view_internal *pattern_view;
	/* ------ output to mvpu_decoder_pattern_v1 ------ */
};

static void free_decode_temp_data(void *p);
static void free_decode_temp_data_output(void *p);
/* ------ to construct pattern from binary sections ------ */

#endif /* __MVPU_DECODER_V1_INTERNAL_H */
