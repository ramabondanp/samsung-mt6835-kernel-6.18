// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#include "mvpu_decoder_v1.h"
#include "mvpu_decoder_ds_list.h"
#include "mvpu_decoder_ds_map.h"
#include "mvpu_decoder_v1_internal.h"
#include "mvpu_decoder_v1_osal.h"

static struct mvpu_decoder_version
mvpu_decoder_get_pattern_version(const uint8_t *bin)
{
	struct mvpu_decoder_version pattern_version = {
		.major_version = 0,
		.minor_version = 0,
		.revision_version = 0,
		.build_version = 0,
	};

	const uint32_t magic_version = 0;
	uint32_t version_num = 0;

	memcpy(&version_num, bin, sizeof(version_num));
	if (version_num != magic_version) {
		MVPU_DECODER_LOG_ERROR("invalid version_num(%u)!\n",
				       version_num);
		goto out;
	}

	bin += 4u;

	uint32_t version_code = 0;

	memcpy(&version_code, bin, sizeof(version_code));
	// bin += 4u;

	const uint32_t major_version = (version_code >> 12u) & 0xf;
	const uint32_t minor_version = (version_code >> 8u) & 0xf;
	const uint32_t revision_version = (version_code >> 4u) & 0xf;
	const uint32_t build_version = (version_code) & 0xf;

	pattern_version = (struct mvpu_decoder_version){
		.major_version = major_version,
		.minor_version = minor_version,
		.revision_version = revision_version,
		.build_version = build_version,
	};

	return pattern_version;

out:
	return pattern_version;
}

static const struct mvpu_decoder_version decoder_version_30 = {
	.major_version = 3,
	.minor_version = 7,
	.revision_version = 0,
	.build_version = 0,
};

static bool is_compatable_30(struct mvpu_decoder_version *pattern_version)
{
	if ((pattern_version->major_version !=
	     decoder_version_30.major_version) ||
	    (pattern_version->minor_version !=
	     decoder_version_30.minor_version)) {
		MVPU_DECODER_LOG_ERROR(
			"Pattern version(%u.%u.%u.%u) is not compatible with decoder(%u.%u.%u.%u)!\n",
			pattern_version->major_version,
			pattern_version->minor_version,
			pattern_version->revision_version,
			pattern_version->build_version,
			decoder_version_30.major_version,
			decoder_version_30.minor_version,
			decoder_version_30.revision_version,
			decoder_version_30.build_version);
		return false;
	}

	return true;
}

static const struct mvpu_decoder_version decoder_version_31_swrgo = {
	.major_version = 4,
	.minor_version = 0,
	.revision_version = 0,
	.build_version = 0,
};

static bool is_compatable_31_swrgo(struct mvpu_decoder_version *pattern_version)
{
	if ((pattern_version->major_version !=
	     decoder_version_31_swrgo.major_version) ||
	    (pattern_version->minor_version !=
	     decoder_version_31_swrgo.minor_version)) {
		MVPU_DECODER_LOG_ERROR(
			"Pattern version(%u.%u.%u.%u) is not compatible with decoder(%u.%u.%u.%u)!\n",
			pattern_version->major_version,
			pattern_version->minor_version,
			pattern_version->revision_version,
			pattern_version->build_version,
			decoder_version_31_swrgo.major_version,
			decoder_version_31_swrgo.minor_version,
			decoder_version_31_swrgo.revision_version,
			decoder_version_31_swrgo.build_version);
		return false;
	}

	return true;
}

static const struct mvpu_decoder_version decoder_version_31 = {
	.major_version = 4,
	.minor_version = 1,
	.revision_version = 0,
	.build_version = 0,
};

static bool is_compatable_31(struct mvpu_decoder_version *pattern_version)
{
	if ((pattern_version->major_version !=
	     decoder_version_31.major_version) ||
	    (pattern_version->minor_version >
	     decoder_version_31.minor_version)) {
		MVPU_DECODER_LOG_ERROR(
			"Pattern version(%u.%u.%u.%u) is not compatible with decoder(%u.%u.%u.%u)!\n",
			pattern_version->major_version,
			pattern_version->minor_version,
			pattern_version->revision_version,
			pattern_version->build_version,
			decoder_version_31.major_version,
			decoder_version_31.minor_version,
			decoder_version_31.revision_version,
			decoder_version_31.build_version);
		return false;
	}

	if ((pattern_version->major_version ==
	     decoder_version_31_swrgo.major_version) &&
	    (pattern_version->minor_version ==
	     decoder_version_31_swrgo.minor_version)) {
		MVPU_DECODER_LOG_ERROR(
			"MVPU 31 SWRGO Pattern version(%u.%u.%u.%u) is not compatible on MVPU 31!\n",
			pattern_version->major_version,
			pattern_version->minor_version,
			pattern_version->revision_version,
			pattern_version->build_version);
		return false;
	}

	return true;
}

static struct section_header read_header(const uint8_t *read_header_ptr)
{
	struct bin_header {
		uint32_t id;
		uint32_t size;
		uint32_t dummy;
		uint32_t item_count;
	} __packed;

	struct bin_header *bin_header = (struct bin_header *)read_header_ptr;

	struct section_header section_header = {
		.id = bin_header->id,
		.size = bin_header->size,
		.item_count = bin_header->item_count,
		.section = read_header_ptr,
	};

	MVPU_DECODER_LOG_INFO("%s: id(%u), size(%u), item_count(%u)\n",
			      __func__, bin_header->id, bin_header->size,
			      bin_header->item_count);

	return section_header;
}

static int read_headers(struct decode_temp_data *decode_temp_data)
{
	struct mvpu_decoder_list *header_list = NULL;

	header_list = mvpu_decoder_list_create();
	if (!header_list) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	for (const uint8_t *bin_header = decode_temp_data->header;
	     bin_header < decode_temp_data->end;) {
		struct section_header *header = mvpu_malloc(sizeof(*header));

		if (!header) {
			MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
			goto out;
		}

		*header = read_header(bin_header);

		bin_header += header->size;
		if (mvpu_decoder_list_push_back(header_list, (void *)header) !=
		    0) {
			mvpu_free(header);
			MVPU_DECODER_LOG_ERROR("failed to list_push_back!\n");
			goto out;
		}
	}

	decode_temp_data->header_list = header_list;

	return 0;

out:
	mvpu_decoder_list_destroy(header_list, mvpu_free);

	return -1;
}

static int read_buffer_info_section(struct decode_temp_data *decode_temp_data,
				    const struct section_header *header)
{
	const uint8_t *section = header->section;

	section += section_header_size();

	const size_t buffer_info_num = header->item_count;

	struct buffer_info *buffer_info =
		mvpu_calloc(buffer_info_num, sizeof(*buffer_info));
	if (!buffer_info) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	struct bin_buffer_info {
		uint32_t id;
		uint32_t init_data_offset;
		uint32_t buffer_attr;
		uint32_t size;
	} __packed;

	enum bin_buffer_type {
		BIN_SYSTEM_COMMAND_BUFFER = 0x80060004,
		BIN_SYSTEM_DATA_BUFFER = 0x80060000,
		BIN_SYSTEM_RECORDED_BUFFER = 0x0,
		BIN_SYSTEM_MALLOC_ONLY_BUFFER = 0x6,
		BIN_USER_IO_BUFFER = 0x2,
		BIN_USER_TCM_BUFFER = 0x5,
	};

	for (size_t i = 0; i < buffer_info_num; i++) {
		struct bin_buffer_info *bin_buffer_info =
			(struct bin_buffer_info *)section;
		uint32_t buffer_attr = bin_buffer_info->buffer_attr;

		enum buffer_type buffer_type = UNKNOWN_BUFFER;
		bool need_init = false;

		if ((buffer_attr == BIN_SYSTEM_COMMAND_BUFFER) ||
		    (buffer_attr == BIN_SYSTEM_DATA_BUFFER) ||
		    (buffer_attr == BIN_SYSTEM_RECORDED_BUFFER) ||
		    (buffer_attr == BIN_SYSTEM_MALLOC_ONLY_BUFFER)) {
			buffer_type = SYSTEM_BUFFER;
			need_init =
				(buffer_attr == BIN_SYSTEM_MALLOC_ONLY_BUFFER) ?
					false :
					true;
		} else if ((buffer_attr == BIN_USER_IO_BUFFER) ||
			   (buffer_attr ==
			    BIN_USER_TCM_BUFFER)) { /* refer TCM as an argument */
			buffer_type = USER_IO_BUFFER;
		} else {
			MVPU_DECODER_LOG_ERROR(
				"not supported buffer_attr: id(%u), init_data_offset(%u), buffer_attr(%u), size(%u)!\n",
				bin_buffer_info->id,
				bin_buffer_info->init_data_offset,
				bin_buffer_info->buffer_attr,
				bin_buffer_info->size);
			goto out;
		}

		buffer_info[i] = (struct buffer_info){
			.buffer_id = bin_buffer_info->id,
			.init_data_offset = bin_buffer_info->init_data_offset,
			.buffer_type = buffer_type,
			.size = bin_buffer_info->size,
			.need_init = need_init,
		};

		MVPU_DECODER_LOG_INFO(
			"read_buffer_info: i(%zu), id(%zu), init_data_offset(%zu), buffer_attr(%u), size(%zu)\n",
			i, buffer_info[i].buffer_id,
			buffer_info[i].init_data_offset,
			buffer_info[i].buffer_type, buffer_info[i].size);

		section += sizeof(*bin_buffer_info);
	}

	decode_temp_data->buffer_info_num = buffer_info_num;
	decode_temp_data->buffer_info = buffer_info;

	return 0;

out:
	mvpu_free(buffer_info);
	return -1;
}

static int read_buffer_name_section(struct decode_temp_data *decode_temp_data,
				    const struct section_header *header)
{
	const uint8_t *section = header->section;

	section += section_header_size();

	const size_t buffer_name_num = header->item_count;

	struct mvpu_decoder_map *buffer_id_to_name = NULL;

	buffer_id_to_name = mvpu_decoer_map_create();
	if (!buffer_id_to_name) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	struct bin_buffer_name {
		uint32_t id;
		uint32_t name_len; /* includes '\0' */
		uint32_t size;
		uint32_t attribute;
		/* const char name_view[name_len] */
	} __packed;

	for (size_t i = 0; i < buffer_name_num; i++) {
		struct bin_buffer_name *bin_buffer_name =
			(struct bin_buffer_name *)section;
		const char *name_view =
			(char *)(section + sizeof(*bin_buffer_name));
		const uint32_t id = bin_buffer_name->id;

		struct buffer_name_info *buffer_name_info =
			mvpu_malloc(sizeof(*buffer_name_info));
		if (!buffer_name_info) {
			MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
			goto out;
		}
		*buffer_name_info = (struct buffer_name_info){
			.size = bin_buffer_name->size,
			.attribute = bin_buffer_name->attribute,
			.name_len = bin_buffer_name->name_len,
			.name_view = name_view,
		};
		if (mvpu_decoder_map_insert(buffer_id_to_name, id,
					    buffer_name_info)) {
			MVPU_DECODER_LOG_ERROR(
				"failed to insert buffer_id_to_name id(%u)!\n",
				id);
			mvpu_free(buffer_name_info);
			goto out;
		}

		MVPU_DECODER_LOG_INFO(
			"buffer_name_info: i(%zu), id(%u), nameSizes(%zu), size(%zu), attribute(%u), name_view(%s)\n",
			i, id, buffer_name_info->name_len,
			buffer_name_info->size, buffer_name_info->attribute,
			buffer_name_info->name_view);

		section +=
			sizeof(*bin_buffer_name) + buffer_name_info->name_len;
	}

	decode_temp_data->buffer_id_to_name = buffer_id_to_name;
	decode_temp_data->buffer_name_num = buffer_name_num;

	return 0;

out:
	mvpu_decoder_map_destroy(buffer_id_to_name, mvpu_free);
	return -1;
}

static int read_replace_info_section(struct decode_temp_data *decode_temp_data,
				     const struct section_header *header)
{
	(void)(decode_temp_data);
	(void)(header);
	MVPU_DECODER_LOG_ERROR(
		"replace rule info section is not supported.(use replace info nbit section instead)\n");
	return -1;
}

static int
read_kernel_arg_info_section(struct decode_temp_data *decode_temp_data,
			     const struct section_header *header)
{
	(void)(decode_temp_data);
	(void)(header);
	MVPU_DECODER_LOG_INFO("skip kernel_arg_info section\n");
	return 0;
}

static int
read_kernel_arg_property_section(struct decode_temp_data *decode_temp_data,
				 const struct section_header *header)
{
	const uint8_t *section = header->section;

	section += section_header_size();

	const size_t kernel_arg_property_num = header->item_count;

	struct kernel_arg_property *kernel_arg_property = mvpu_calloc(
		kernel_arg_property_num, sizeof(*kernel_arg_property));
	if (!kernel_arg_property) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	struct bin_kernel_arg_property {
		uint32_t buffer_id;
		uint32_t arg_size;
		uint32_t arg_id;
		uint32_t name_len; /* includes '\0' */
		/* const char name_view[name_len] */
		/* uint32_t replace_rule_num */
	} __packed;

	struct bin_kernel_replace_rule {
		uint32_t replace_offset;
		uint32_t buffer_offset;
		uint32_t replace_size;
	} __packed;

	for (size_t i = 0; i < kernel_arg_property_num; i++) {
		struct bin_kernel_arg_property *bin_kernel_arg_property =
			(struct bin_kernel_arg_property *)section;
		const char *name_view =
			(char *)(section + sizeof(*bin_kernel_arg_property));

		section += sizeof(*bin_kernel_arg_property) +
			   bin_kernel_arg_property->name_len;

		uint32_t replace_rule_num = 0;

		memcpy(&replace_rule_num, section, sizeof(replace_rule_num));
		section += sizeof(replace_rule_num);

		struct kernel_replace_rule *replace_rule = NULL;

		replace_rule =
			mvpu_calloc(replace_rule_num, sizeof(*replace_rule));
		if (!replace_rule) {
			MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
			goto out;
		}

		MVPU_DECODER_LOG_INFO(
			"kernel_arg_property: i(%zu), buffer_id(%u), arg_size(%u), arg_id(%u) name_len(%u) name(%s) replace_rule_num(%u)\n",
			i, bin_kernel_arg_property->buffer_id,
			bin_kernel_arg_property->arg_size,
			bin_kernel_arg_property->arg_id,
			bin_kernel_arg_property->name_len, name_view,
			replace_rule_num);

		for (size_t j = 0; j < replace_rule_num; j++) {
			struct bin_kernel_replace_rule *bin_kernel_replace_rule =
				(struct bin_kernel_replace_rule *)section;
			MVPU_DECODER_LOG_INFO(
				"kernel_replace_rule: j(%zu), replace_offset(%u), buffer_offset(%u), replace_size(%u)\n",
				j, bin_kernel_replace_rule->replace_offset,
				bin_kernel_replace_rule->buffer_offset,
				bin_kernel_replace_rule->replace_size);

			replace_rule[j] = (struct kernel_replace_rule){
				.argument_value_offset =
					bin_kernel_replace_rule->replace_offset,
				.site_buffer_id =
					bin_kernel_arg_property->buffer_id,
				.site_buffer_offset =
					bin_kernel_replace_rule->buffer_offset,
				.replace_size =
					bin_kernel_replace_rule->replace_size,
			};

			section += sizeof(*bin_kernel_replace_rule);
		}

		kernel_arg_property[i] = (struct kernel_arg_property){
			.buffer_id = bin_kernel_arg_property->buffer_id,
			.arg_size = bin_kernel_arg_property->arg_size,
			.arg_id = bin_kernel_arg_property->arg_id,
			.name_len = bin_kernel_arg_property->name_len,
			.name_view = name_view,
			.replace_rule_num = replace_rule_num,
			.replace_rules = replace_rule,
		};
	}

	decode_temp_data->kernel_arg_property = kernel_arg_property;
	decode_temp_data->kernel_arg_property_num = kernel_arg_property_num;

	return 0;

out:
	if (kernel_arg_property) {
		for (size_t i = 0; i < kernel_arg_property_num; i++)
			mvpu_free(kernel_arg_property[i].replace_rules);
		mvpu_free(kernel_arg_property);
	}

	return -1;
}

static int read_param_section(struct decode_temp_data *decode_temp_data,
			      const struct section_header *header)
{
	(void)(decode_temp_data);
	(void)(header);
	MVPU_DECODER_LOG_INFO(
		"skip parameter section(apusysSubCmd parameters)\n");
	return 0;
}

static int read_buffer_data_section(struct decode_temp_data *decode_temp_data,
				    const struct section_header *header)
{
	const uint8_t *section = header->section;

	section += section_header_size();

	decode_temp_data->init_data_view = section;

	return 0;
}

static int read_pattern_info_section(struct decode_temp_data *decode_temp_data,
				     const struct section_header *header)
{
	(void)(decode_temp_data);
	(void)(header);
	MVPU_DECODER_LOG_INFO(
		"skip pattern info section(instance key, local key)\n");
	return 0;
}

static int
read_buffer_info_ext_section(struct decode_temp_data *decode_temp_data,
			     const struct section_header *header)
{
	const uint8_t *section = header->section;

	section += section_header_size();

	const size_t buffer_info_ext_num = header->item_count;

	struct mvpu_decoder_map *buffer_id_to_info_ext =
		mvpu_decoer_map_create();
	if (!buffer_id_to_info_ext) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		return -1;
	}

	struct bin_buffer_info_ext {
		uint32_t id;
		uint32_t alignment_constraint_exponent;
		uint32_t support_bit;
		uint32_t reserved;
	} __packed;

	for (size_t i = 0; i < buffer_info_ext_num; i++) {
		struct bin_buffer_info_ext *bin_buffer_info_ext =
			(struct bin_buffer_info_ext *)section;
		MVPU_DECODER_LOG_INFO(
			"buffer_info_ext: i(%zu), id(%u), support_bit(%u), alignment_constraint_exponent(%u)\n",
			i, bin_buffer_info_ext->id,
			bin_buffer_info_ext->support_bit,
			bin_buffer_info_ext->alignment_constraint_exponent);

		const uint32_t id = bin_buffer_info_ext->id;

		struct buffer_info_ext *buffer_info_ext =
			mvpu_malloc(sizeof(*buffer_info_ext));
		if (!buffer_info_ext) {
			MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
			return -1;
		}

		*buffer_info_ext = (struct buffer_info_ext){
			.support_bit = bin_buffer_info_ext->support_bit,
			.alignment_constraint =
				(size_t)1
				<< bin_buffer_info_ext
					   ->alignment_constraint_exponent,
		};

		if (mvpu_decoder_map_insert(buffer_id_to_info_ext, id,
					    buffer_info_ext)) {
			MVPU_DECODER_LOG_ERROR(
				"failed to insert buffer_id_to_info_ext id(%u)!\n",
				id);
			mvpu_free(buffer_info_ext);
			goto out;
		}

		section += sizeof(*bin_buffer_info_ext);
	}

	decode_temp_data->buffer_id_to_info_ext = buffer_id_to_info_ext;
	decode_temp_data->info_ext_num = buffer_info_ext_num;

	return 0;

out:
	mvpu_decoder_map_destroy(buffer_id_to_info_ext, mvpu_free);
	return -1;
}

static int
read_replace_info_nbit_section(struct decode_temp_data *decode_temp_data,
			       const struct section_header *header)
{
	const uint8_t *section = header->section;

	section += section_header_size();

	struct mvpu_decoder_map *buffer_id_to_replace_info =
		mvpu_decoer_map_create();
	if (!buffer_id_to_replace_info) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		return -1;
	}

	const size_t replace_info_nbit_num = header->item_count;

	struct bin_replace_info_nbit {
		uint32_t ref_buffer_id;
		uint64_t ref_buffer_offset;
		uint32_t site_buffer_id;
		uint32_t replace_rule_num;
	} __packed;

	struct bin_replace_rule {
		uint32_t dst_offset;
		uint8_t ref_start_bit;
		uint8_t site_start_bit;
		uint8_t bit_length;
		uint8_t reserved;
	} __packed;

	/* first round: accumalte replace_rule_num, fill ref_buffer_id, ref_buffer_offset, replace_rule_num */
	const uint8_t *section_replace_rule_num = section;

	for (size_t i = 0; i < replace_info_nbit_num; i++) {
		struct bin_replace_info_nbit *bin_replace_info_nbit =
			(struct bin_replace_info_nbit *)section_replace_rule_num;
		MVPU_DECODER_LOG_INFO(
			"replace_info_nbit: i(%zu), ref_buffer_id(%u), ref_buffer_offset(%llu), site_buffer_id(%u), replace_rule_num(%u)\n",
			i, bin_replace_info_nbit->ref_buffer_id,
			(unsigned long long)
				bin_replace_info_nbit->ref_buffer_offset,
			bin_replace_info_nbit->site_buffer_id,
			bin_replace_info_nbit->replace_rule_num);

		const uint32_t ref_buffer_id =
			bin_replace_info_nbit->ref_buffer_id;
		const uint32_t replace_rule_num =
			bin_replace_info_nbit->replace_rule_num;

		{
			struct replace_info_nbit *replace_info_nbit =
				mvpu_decoder_map_get(buffer_id_to_replace_info,
						     ref_buffer_id);
			if (replace_info_nbit) {
				replace_info_nbit->replace_rule_num +=
					replace_rule_num;
				section_replace_rule_num +=
					sizeof(*bin_replace_info_nbit) +
					replace_rule_num *
						sizeof(struct bin_replace_rule);
				continue;
			}
		}

		struct replace_info_nbit *replace_info_nbit =
			mvpu_malloc(sizeof(*replace_info_nbit));
		if (!replace_info_nbit) {
			MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
			goto out;
		}

		*replace_info_nbit = (struct replace_info_nbit){
			.ref_buffer_id = ref_buffer_id,
			.replace_rule_num = replace_rule_num,
			.replace_rules = NULL,
			.replace_rule_index = 0,
		};

		if (mvpu_decoder_map_insert(buffer_id_to_replace_info,
					    ref_buffer_id, replace_info_nbit)) {
			MVPU_DECODER_LOG_ERROR(
				"failed to insert buffer_id_to_replace_info ref_buffer_id(%u)!\n",
				ref_buffer_id);
			free_replace_info_nbit(replace_info_nbit);
			goto out;
		}

		section_replace_rule_num +=
			sizeof(*bin_replace_info_nbit) +
			replace_rule_num * sizeof(struct bin_replace_rule);
	}

	/* second round: fill replace_rules, use replace_rule_index as working index */
	for (size_t i = 0; i < replace_info_nbit_num; i++) {
		struct bin_replace_info_nbit *bin_replace_info_nbit =
			(struct bin_replace_info_nbit *)section;
		const uint32_t ref_buffer_id =
			bin_replace_info_nbit->ref_buffer_id;

		struct replace_info_nbit *replace_info_nbit =
			mvpu_decoder_map_get(buffer_id_to_replace_info,
					     ref_buffer_id);
		if (!replace_info_nbit) {
			MVPU_DECODER_LOG_ERROR(
				"failed to get replace_info_nbit ref_buffer_id(%u)!\n",
				ref_buffer_id);
			free_replace_info_nbit(replace_info_nbit);
			goto out;
		}

		/* first time */
		if (replace_info_nbit->replace_rule_index == 0) {
			struct buffer_replace_rule *replace_rules =
				mvpu_calloc(replace_info_nbit->replace_rule_num,
					    sizeof(*replace_rules));
			if (!replace_rules) {
				MVPU_DECODER_LOG_ERROR(
					"failed to alloc memory!\n");
				goto out;
			}
			replace_info_nbit->replace_rules = replace_rules;
		}

		section += sizeof(*bin_replace_info_nbit);

		for (size_t j = 0; j < bin_replace_info_nbit->replace_rule_num;
		     j++) {
			struct bin_replace_rule *bin_replace_rule =
				(struct bin_replace_rule *)section;
			MVPU_DECODER_LOG_INFO(
				"replace_info_nbit: i(%zu), j(%zu), dst_offset(%u), ref_start_bit(%u), site_start_bit(%u), bit_length(%u)\n",
				i, j, bin_replace_rule->dst_offset,
				bin_replace_rule->ref_start_bit,
				bin_replace_rule->site_start_bit,
				bin_replace_rule->bit_length);

			if (((bin_replace_rule->ref_start_bit +
			      bin_replace_rule->bit_length) <
			     sizeof(mvpu_decoder_iova)) &&
			    ((bin_replace_rule->site_start_bit +
			      bin_replace_rule->bit_length) <
			     sizeof(mvpu_decoder_iova))) {
				MVPU_DECODER_LOG_ERROR(
					"ref_start_bit(%hhu), site_start_bit(%hhu), bit_length(%hhu) is invalid\n",
					bin_replace_rule->ref_start_bit,
					bin_replace_rule->site_start_bit,
					bin_replace_rule->bit_length);
				goto out;
			}

			replace_info_nbit->replace_rules
				[replace_info_nbit->replace_rule_index] =
				(struct buffer_replace_rule){
					.site_buffer_id =
						bin_replace_info_nbit
							->site_buffer_id,
					.ref_buffer_offset =
						bin_replace_info_nbit
							->ref_buffer_offset,
					.ref_start_bit =
						bin_replace_rule->ref_start_bit,
					.site_offset =
						bin_replace_rule->dst_offset,
					.site_start_bit =
						bin_replace_rule->site_start_bit,
					.bit_length =
						bin_replace_rule->bit_length,
				};

			replace_info_nbit->replace_rule_index++;

			section += sizeof(*bin_replace_rule);
		}
	}

	decode_temp_data->buffer_id_to_replace_info = buffer_id_to_replace_info;
	decode_temp_data->replace_info_num = replace_info_nbit_num;

	return 0;

out:
	mvpu_decoder_map_destroy(buffer_id_to_replace_info,
				 free_replace_info_nbit);

	return -1;
}

static void free_replace_info_nbit(void *p)
{
	if (!p)
		return;

	struct replace_info_nbit *replace_info_nbit =
		(struct replace_info_nbit *)p;
	mvpu_free(replace_info_nbit->replace_rules);
	mvpu_free(replace_info_nbit);
};

static int read_section(void *val, void *ctx)
{
	const struct section_header *header = val;
	struct decode_temp_data *decode_temp_data = ctx;

	if (header->id == CONTENT_TABLE_SECTION) {
		/* bypass ContentTableSection */
		return 0;
	} else if (header->id == BUFFER_INFO_SECTION) {
		return read_buffer_info_section(decode_temp_data, header);
	} else if (header->id == BUFFER_NAME_SECTION) {
		return read_buffer_name_section(decode_temp_data, header);
	} else if (header->id == REPLACE_INFO_SECTION) {
		return read_replace_info_section(decode_temp_data, header);
	} else if (header->id == KERNEL_ARGINFO_SECTION) {
		return read_kernel_arg_info_section(decode_temp_data, header);
	} else if (header->id == KERNEL_ARG_PROPERTY_SECTION) {
		return read_kernel_arg_property_section(decode_temp_data,
							header);
	} else if (header->id == PARAM_SECTION) {
		return read_param_section(decode_temp_data, header);
	} else if (header->id == BUFFER_DATA_SECTION) {
		return read_buffer_data_section(decode_temp_data, header);
	} else if (header->id == PATTERN_INFO_SECTION) {
		return read_pattern_info_section(decode_temp_data, header);
	} else if (header->id == BUFFER_INFO_EXT_SECTION) {
		return read_buffer_info_ext_section(decode_temp_data, header);
	} else if (header->id == REPLACE_INFO_NBIT_SECTION) {
		return read_replace_info_nbit_section(decode_temp_data, header);
	}

	MVPU_DECODER_LOG_ERROR(
		"unknown section: ID(%zu), size(%zu), item_count(%zu)\n",
		header->id, header->size, header->item_count);
	return -1;
}

static int read_sections(struct decode_temp_data *decode_temp_data)
{
	return mvpu_decoder_list_foreach(decode_temp_data->header_list,
					 read_section, decode_temp_data);
}

struct create_system_buffer_requirement_ctx {
	size_t index;
	struct mvpu_decoder_system_buffer_requirement
		*system_buffer_requirement_v;
};

static int create_system_buffer_requirement(unsigned long buffer_id, void *val,
					    void *ctx)
{
	(void)(buffer_id);
	const struct buffer_requirement_priv *buffer_requirement_priv = val;
	struct create_system_buffer_requirement_ctx
		*create_system_buffer_requirement_ctx = ctx;

	struct mvpu_decoder_system_buffer_requirement
		*system_buffer_requirement_v =
			&create_system_buffer_requirement_ctx
				 ->system_buffer_requirement_v
					 [create_system_buffer_requirement_ctx
						  ->index];
	*system_buffer_requirement_v =
		(struct mvpu_decoder_system_buffer_requirement){
			.buffer_id = buffer_requirement_priv->buffer_id,
			.name_len = buffer_requirement_priv->name_len,
			.name = buffer_requirement_priv->name_view,
			.size = buffer_requirement_priv->size,
			.align = buffer_requirement_priv->alignment_constraint,
		};

	create_system_buffer_requirement_ctx->index++;

	return 0;
}

struct create_argument_info_ctx {
	size_t index;
	struct mvpu_decoder_argument_info *argument_info_v;
};

static int create_argument_info(unsigned long argument_id, void *val, void *ctx)
{
	const struct argument_info_priv *argument_info_priv = val;
	struct create_argument_info_ctx *create_argument_info = ctx;

	struct mvpu_decoder_argument_info *argument_info =
		&create_argument_info
			 ->argument_info_v[create_argument_info->index];

	switch (argument_info_priv->type) {
	case MVPU_DECODER_ARGUMENT_TYPE_IO_BUFFER:
		*argument_info = (struct mvpu_decoder_argument_info){
			.argument_id = argument_id,
			.name_len =
				argument_info_priv->info.memory_info.name_len,
			.name = argument_info_priv->info.memory_info.name_view,
			.size = argument_info_priv->info.memory_info.size,
			.argument_type = argument_info_priv->type,
		};
		break;
	case MVPU_DECODER_ARGUMENT_TYPE_KERNEL_ARGUMENT:
		*argument_info = (struct mvpu_decoder_argument_info){
			.argument_id = argument_id,
			.name_len =
				argument_info_priv->info
					.kernel_argument_value_info.name_len,
			.name = argument_info_priv->info
					.kernel_argument_value_info.name_view,
			.size = argument_info_priv->info
					.kernel_argument_value_info.size,
			.argument_type = argument_info_priv->type,
		};
		break;
	}

	create_argument_info->index++;

	return 0;
}

static int create_pattern_view(struct decode_temp_data *decode_temp_data)
{
	const size_t system_buffer_requirement_num =
		decode_temp_data->system_buffer_requirement_num;
	struct mvpu_decoder_map *buffer_id_to_buffer_requirement_priv =
		decode_temp_data->buffer_id_to_buffer_requirement_priv;

	const size_t argument_num = decode_temp_data->argument_info_num;
	struct mvpu_decoder_map *argument_id_to_argument_info_priv =
		decode_temp_data->argument_id_to_argument_info_priv;

	struct mvpu_decoder_pattern_view_internal *pattern_view =
		mvpu_malloc(sizeof(*pattern_view));
	struct mvpu_decoder_system_buffer_requirement
		*system_buffer_requirement_v =
			mvpu_calloc(system_buffer_requirement_num,
				    sizeof(*system_buffer_requirement_v));
	struct mvpu_decoder_argument_info *argument_info_v =
		mvpu_calloc(argument_num, sizeof(*argument_info_v));
	if (!pattern_view || !system_buffer_requirement_v || !argument_info_v) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	struct create_system_buffer_requirement_ctx
		create_system_buffer_requirement_ctx = {
			.index = 0,
			.system_buffer_requirement_v =
				system_buffer_requirement_v,
		};
	mvpu_decoder_map_foreach(buffer_id_to_buffer_requirement_priv,
				 create_system_buffer_requirement,
				 &create_system_buffer_requirement_ctx);

	struct create_argument_info_ctx create_argument_info_ctx = {
		.index = 0,
		.argument_info_v = argument_info_v,
	};
	mvpu_decoder_map_foreach(argument_id_to_argument_info_priv,
				 create_argument_info,
				 &create_argument_info_ctx);

	*pattern_view = (struct mvpu_decoder_pattern_view_internal){
		.system_buffer_requirement_num = system_buffer_requirement_num,
		.argument_num = argument_num,
		.system_buffer_requirement_v = system_buffer_requirement_v,
		.argument_info_v = argument_info_v,
	};

	decode_temp_data->pattern_view = pattern_view;

	return 0;

out:
	mvpu_free(argument_info_v);
	mvpu_free(system_buffer_requirement_v);
	mvpu_free(pattern_view);

	return -1;
}

static void
free_pattern_view(struct mvpu_decoder_pattern_view_internal *pattern_view)
{
	if (!pattern_view)
		return;

	mvpu_free(pattern_view->argument_info_v);
	mvpu_free(pattern_view->system_buffer_requirement_v);
	mvpu_free(pattern_view);
}

static int create_pattern_resource(struct decode_temp_data *decode_temp_data)
{
	size_t system_buffer_requirement_num = 0;
	struct mvpu_decoder_map *buffer_id_to_buffer_requirement_priv =
		mvpu_decoer_map_create();
	size_t argument_info_num = 0;
	struct mvpu_decoder_map *argument_id_to_argument_info_priv =
		mvpu_decoer_map_create();

	if (!buffer_id_to_buffer_requirement_priv ||
	    !argument_id_to_argument_info_priv) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	for (size_t i = 0; i < decode_temp_data->buffer_info_num; i++) {
		const struct buffer_info *buffer_info =
			&decode_temp_data->buffer_info[i];
		const enum buffer_type buffer_attr = buffer_info->buffer_type;

		const size_t id = buffer_info->buffer_id;

		const struct buffer_name_info *buffer_name_info =
			mvpu_decoder_map_get(
				decode_temp_data->buffer_id_to_name, id);
		if (buffer_name_info == NULL) {
			MVPU_DECODER_LOG_ERROR(
				"cannot find buffer_name_info id(%zu)!\n", id);
			goto out;
		}

		const struct buffer_info_ext *buffer_info_ext =
			mvpu_decoder_map_get(
				decode_temp_data->buffer_id_to_info_ext, id);
		if (buffer_info_ext == NULL) {
			MVPU_DECODER_LOG_ERROR(
				"cannot find buffer_info_ext id(%zu)!\n", id);
			goto out;
		}

		const uint8_t *init_data_view =
			(buffer_info->need_init) ?
				decode_temp_data->init_data_view +
					buffer_info->init_data_offset :
				NULL;

		size_t replace_rule_num = 0;
		struct buffer_replace_rule *replace_rules = NULL;

		struct replace_info_nbit *replace_info = mvpu_decoder_map_get(
			decode_temp_data->buffer_id_to_replace_info, id);
		if (replace_info) {
			replace_rule_num = replace_info->replace_rule_num;
			replace_rules = replace_info->replace_rules;
		}

		if (buffer_attr == SYSTEM_BUFFER) {
			struct buffer_requirement_priv *buffer_requirement_priv =
				mvpu_malloc(sizeof(*buffer_requirement_priv));
			if (!buffer_requirement_priv) {
				MVPU_DECODER_LOG_ERROR(
					"failed to alloc memory!\n");
				goto out;
			}

			*buffer_requirement_priv = (struct buffer_requirement_priv){
				.buffer_id = id,
				.size = buffer_info->size,
				.name_len = buffer_name_info->name_len,
				.name_view = buffer_name_info->name_view,
				.support_bit = buffer_info_ext->support_bit,
				.alignment_constraint =
					buffer_info_ext->alignment_constraint,
				.need_init = buffer_info->need_init,
				.init_data_view = init_data_view,
				.replace_rule_num = replace_rule_num,
				.replace_rules =
					replace_rules, /* transfer the owner ship from replace_info_nbit */
			};
			if (replace_info)
				replace_info->replace_rules = NULL;

			if (mvpu_decoder_map_insert(
				    buffer_id_to_buffer_requirement_priv, id,
				    buffer_requirement_priv)) {
				MVPU_DECODER_LOG_ERROR(
					"failed to insert buffer_id_to_buffer_requirement_priv id(%zu)!\n",
					id);
				free_buffer_requirement_priv(
					buffer_requirement_priv);
				goto out;
			}

			system_buffer_requirement_num++;

			MVPU_DECODER_LOG_INFO(
				"system buffer: id(%zu), size(%zu), name_view(%s), support_bit(%zu), alignment_constraint(%zu), need_init(%d), replace_rule_num(%zu)\n",
				buffer_requirement_priv->buffer_id,
				buffer_requirement_priv->size,
				buffer_requirement_priv->name_view,
				buffer_requirement_priv->support_bit,
				buffer_requirement_priv->alignment_constraint,
				buffer_requirement_priv->need_init,
				buffer_requirement_priv->replace_rule_num);
		} else if (buffer_attr == USER_IO_BUFFER) {
			struct argument_info_priv *argument_info_priv =
				mvpu_malloc(sizeof(*argument_info_priv));
			if (!argument_info_priv) {
				MVPU_DECODER_LOG_ERROR(
					"failed to alloc memory!\n");
				goto out;
			}

			*argument_info_priv = (struct argument_info_priv){
				.type = MVPU_DECODER_ARGUMENT_TYPE_IO_BUFFER,
				.info.memory_info.buffer_id = id,
				.info.memory_info.size = buffer_info->size,
				.info.memory_info.name_len =
					buffer_name_info->name_len,
				.info.memory_info.name_view =
					buffer_name_info->name_view,
				.info.memory_info.need_init =
					buffer_info->need_init,
				.info.memory_info.init_data_view =
					init_data_view,
				.info.memory_info.support_bit =
					buffer_info_ext->support_bit,
				.info.memory_info.alignment_constraint =
					buffer_info_ext->alignment_constraint,
				.info.memory_info.replace_rule_num =
					replace_rule_num,
				.info.memory_info.replace_rules =
					replace_rules, /* transfer the owner ship from replace_info_nbit */
			};
			if (replace_info)
				replace_info->replace_rules = NULL;

			if (mvpu_decoder_map_insert(
				    argument_id_to_argument_info_priv,
				    argument_info_num, argument_info_priv)) {
				MVPU_DECODER_LOG_ERROR(
					"failed to insert argument_id_to_argument_info_priv argument id(%zu)!\n",
					argument_info_num);
				mvpu_free_argument_info_priv(
					argument_info_priv);
				goto out;
			}

			MVPU_DECODER_LOG_INFO(
				"argument buffer: argument id(%zu), buffer id(%zu), size(%zu), name_view(%s), support_bit(%zu), alignment_constraint(%zu), replace_rule_num(%zu)\n",
				argument_info_num,
				argument_info_priv->info.memory_info.buffer_id,
				argument_info_priv->info.memory_info.size,
				argument_info_priv->info.memory_info.name_view,
				argument_info_priv->info.memory_info.support_bit,
				argument_info_priv->info.memory_info
					.alignment_constraint,
				argument_info_priv->info.memory_info
					.replace_rule_num);

			argument_info_num++;
		} else {
			MVPU_DECODER_LOG_ERROR(
				"unknown buffer type: id(%zu), init_data_offset(%zu), buffer_type(%u), size(%zu)!\n",
				buffer_info->buffer_id,
				buffer_info->init_data_offset,
				buffer_info->buffer_type, buffer_info->size);
			goto out;
		}
	}

	for (size_t i = 0; i < decode_temp_data->kernel_arg_property_num; i++) {
		struct kernel_arg_property *kernel_arg_property =
			&decode_temp_data->kernel_arg_property[i];

		struct argument_info_priv *argument_info_priv =
			mvpu_malloc(sizeof(*argument_info_priv));
		if (!argument_info_priv) {
			MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
			goto out;
		}

		*argument_info_priv = (struct argument_info_priv){
			.type = MVPU_DECODER_ARGUMENT_TYPE_KERNEL_ARGUMENT,
			.info.kernel_argument_value_info.size =
				kernel_arg_property->arg_size,
			.info.kernel_argument_value_info.name_len =
				kernel_arg_property->name_len,
			.info.kernel_argument_value_info.name_view =
				kernel_arg_property->name_view,
			.info.kernel_argument_value_info.replace_rule_num =
				kernel_arg_property->replace_rule_num,
			.info.kernel_argument_value_info.replace_rules =
				kernel_arg_property
					->replace_rules, /* transfer the owner ship from replace_info_nbit */
		};
		kernel_arg_property->replace_rules = NULL;

		if (mvpu_decoder_map_insert(argument_id_to_argument_info_priv,
					    argument_info_num,
					    argument_info_priv)) {
			MVPU_DECODER_LOG_ERROR(
				"failed to insert argument_id_to_argument_info_priv argument id(%zu)!\n",
				argument_info_num);
			mvpu_free_argument_info_priv(argument_info_priv);
			goto out;
		}

		MVPU_DECODER_LOG_INFO(
			"argument value: argument id(%zu), size(%zu), name_view(%s), replace_rule_num(%zu)\n",
			argument_info_num,
			argument_info_priv->info.kernel_argument_value_info.size,
			argument_info_priv->info.kernel_argument_value_info
				.name_view,
			argument_info_priv->info.kernel_argument_value_info
				.replace_rule_num);

		argument_info_num++;
	}

	if (!system_buffer_requirement_num || !argument_info_num) {
		MVPU_DECODER_LOG_ERROR(
			"invalid binary: system_buffer_requirement_num(%zu), argument_info_num(%zu)!\n",
			system_buffer_requirement_num, argument_info_num);
		goto out;
	}

	decode_temp_data->system_buffer_requirement_num =
		system_buffer_requirement_num;
	decode_temp_data->argument_info_num = argument_info_num;
	decode_temp_data->buffer_id_to_buffer_requirement_priv =
		buffer_id_to_buffer_requirement_priv;
	decode_temp_data->argument_id_to_argument_info_priv =
		argument_id_to_argument_info_priv;

	if (create_pattern_view(decode_temp_data))
		goto out;
	;

	return 0;

out:
	mvpu_decoder_map_destroy(argument_id_to_argument_info_priv,
				 mvpu_free_argument_info_priv);
	mvpu_decoder_map_destroy(buffer_id_to_buffer_requirement_priv,
				 free_buffer_requirement_priv);

	return -1;
}

static void free_buffer_requirement_priv(void *p)
{
	if (!p)
		return;

	struct buffer_requirement_priv *buffer_requirement_priv =
		(struct buffer_requirement_priv *)p;
	mvpu_free(buffer_requirement_priv->replace_rules);
	mvpu_free(buffer_requirement_priv);
};

static struct mvpu_decoder_pattern *
create_pattern(struct mvpu_decoder *decoder, const uint8_t *bin, uint64_t size)
{
	int status = 0;
	struct decode_temp_data *temp_data = NULL;
	struct mvpu_decoder_v1 *decoder_v1 = (struct mvpu_decoder_v1 *)decoder;
	struct mvpu_decoder_pattern_v1 *pattern_v1 = NULL;

	/* read version and header */
	struct mvpu_decoder_version pattern_version =
		mvpu_decoder_get_pattern_version(bin);

	if (!decoder_v1->is_compatable(&pattern_version)) {
		MVPU_DECODER_LOG_ERROR("failed to is_campatable!\n");
		return NULL;
	}

	temp_data = mvpu_zalloc(sizeof(*temp_data));
	if (!temp_data) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	temp_data->bin = bin;
	temp_data->header = bin + version_header_size();
	temp_data->end = bin + size;

	status = read_headers(temp_data);
	if (status) {
		MVPU_DECODER_LOG_ERROR("failed to read_header!\n");
		goto out;
	}

	status = read_sections(temp_data);
	if (status) {
		MVPU_DECODER_LOG_ERROR("failed to read_section!\n");
		goto out;
	}

	status = create_pattern_resource(temp_data);

	if (status) {
		MVPU_DECODER_LOG_ERROR("failed to create_patter!\n");
		goto out;
	}

	pattern_v1 = mvpu_malloc(sizeof(*pattern_v1));
	if (!pattern_v1) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		goto out;
	}

	*pattern_v1 = (struct mvpu_decoder_pattern_v1){
		.bin = bin,
		.size = size,
		.pattern_version = pattern_version,

		.system_buffer_requirement_num =
			temp_data->system_buffer_requirement_num,
		.buffer_id_to_buffer_requirement_priv =
			temp_data->buffer_id_to_buffer_requirement_priv,
		.argument_info_num = temp_data->argument_info_num,
		.argument_id_to_argument_info_priv =
			temp_data->argument_id_to_argument_info_priv,
		.pattern_view = temp_data->pattern_view,
	};

	free_decode_temp_data(temp_data);

	return (struct mvpu_decoder_pattern *)pattern_v1;

out:
	mvpu_free(pattern_v1);

	free_decode_temp_data_output(temp_data);
	free_decode_temp_data(temp_data);

	return NULL;
}

static void free_decode_temp_data_output(void *p)
{
	if (!p)
		return;

	struct decode_temp_data *decode_temp_data =
		(struct decode_temp_data *)p;

	mvpu_decoder_map_destroy(
		decode_temp_data->argument_id_to_argument_info_priv,
		mvpu_free_argument_info_priv);
	mvpu_decoder_map_destroy(
		decode_temp_data->buffer_id_to_buffer_requirement_priv,
		free_buffer_requirement_priv);
	free_pattern_view(decode_temp_data->pattern_view);
};

static void free_decode_temp_data(void *p)
{
	if (!p)
		return;

	struct decode_temp_data *decode_temp_data =
		(struct decode_temp_data *)p;

	if (decode_temp_data->kernel_arg_property) {
		for (size_t i = 0;
		     i < decode_temp_data->kernel_arg_property_num; i++) {
			mvpu_free(decode_temp_data->kernel_arg_property[i]
					  .replace_rules);
		}
		mvpu_free(decode_temp_data->kernel_arg_property);
	}

	mvpu_decoder_map_destroy(decode_temp_data->buffer_id_to_info_ext,
				 mvpu_free);

	mvpu_decoder_map_destroy(decode_temp_data->buffer_id_to_replace_info,
				 free_replace_info_nbit);

	mvpu_decoder_map_destroy(decode_temp_data->buffer_id_to_name,
				 mvpu_free);

	mvpu_free(decode_temp_data->buffer_info);

	mvpu_decoder_list_destroy(decode_temp_data->header_list, mvpu_free);

	mvpu_free(p);
};

static void free_pattern(struct mvpu_decoder_pattern *pattern)
{
	struct mvpu_decoder_pattern_v1 *pattern_v1 =
		(struct mvpu_decoder_pattern_v1 *)pattern;

	mvpu_decoder_map_destroy(pattern_v1->argument_id_to_argument_info_priv,
				 mvpu_free_argument_info_priv);
	mvpu_decoder_map_destroy(
		pattern_v1->buffer_id_to_buffer_requirement_priv,
		free_buffer_requirement_priv);
	free_pattern_view(pattern_v1->pattern_view);

	mvpu_free(pattern_v1);
}

static struct mvpu_decoder *create_decoder_30(void)
{
	struct mvpu_decoder_v1 *decoder = mvpu_malloc(sizeof(*decoder));

	if (!decoder) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		return NULL;
	}

	*decoder = (struct mvpu_decoder_v1){
		.is_compatable = &is_compatable_30,
	};

	return (struct mvpu_decoder *)decoder;
}

static struct mvpu_decoder *create_decoder_31_swrgo(void)
{
	struct mvpu_decoder_v1 *decoder = mvpu_malloc(sizeof(*decoder));

	if (!decoder) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		return NULL;
	}

	*decoder = (struct mvpu_decoder_v1){
		.is_compatable = &is_compatable_31_swrgo,
	};

	return (struct mvpu_decoder *)decoder;
}

static struct mvpu_decoder *create_decoder_31(void)
{
	struct mvpu_decoder_v1 *decoder = mvpu_malloc(sizeof(*decoder));

	if (!decoder) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		return NULL;
	}

	*decoder = (struct mvpu_decoder_v1){
		.is_compatable = &is_compatable_31,
	};

	return (struct mvpu_decoder *)decoder;
}

static void free_decoder(struct mvpu_decoder *decoder)
{
	if (!decoder)
		return;

	struct mvpu_decoder_v1 *decoder_v1 = (struct mvpu_decoder_v1 *)decoder;

	mvpu_free(decoder_v1);
}

static int get_pattern_view(struct mvpu_decoder_pattern *pattern,
			    struct mvpu_decoder_pattern_view *out_pattern_view)
{
	struct mvpu_decoder_pattern_v1 *pattern_v1 =
		(struct mvpu_decoder_pattern_v1 *)pattern;

	*out_pattern_view = (struct mvpu_decoder_pattern_view){
		.system_buffer_requirement_num =
			pattern_v1->pattern_view->system_buffer_requirement_num,
		.system_buffer_requirement_v =
			pattern_v1->pattern_view->system_buffer_requirement_v,
		.argument_num = pattern_v1->pattern_view->argument_num,
		.argument_info_v = pattern_v1->pattern_view->argument_info_v,
	};

	return 0;
}

static int init_system_mem_content(unsigned long key, void *val, void *ctx)
{
	(void)(key);
	const struct buffer_requirement_priv *buffer_requirement_priv = val;
	struct mvpu_decoder_map *buffer_id_to_memory_instance = ctx;
	struct mvpu_decoder_memory *memory_instance =
		mvpu_decoder_map_get(buffer_id_to_memory_instance,
				     buffer_requirement_priv->buffer_id);

	if (!memory_instance) {
		MVPU_DECODER_LOG_ERROR(
			"failed to mvpu_decoder_map_get buffer_id_to_memory_instance with id(%zu)\n",
			buffer_requirement_priv->buffer_id);
		return -1;
	}

	if (!buffer_requirement_priv->need_init)
		return 0;

	memcpy(memory_instance->kva, buffer_requirement_priv->init_data_view,
	       buffer_requirement_priv->size);

	MVPU_DECODER_LOG_INFO("init_system_mem_conten: id(%zu)\n",
			      buffer_requirement_priv->buffer_id);

	return 0;
}

static mvpu_decoder_iova decode_iova_bit(mvpu_decoder_iova value,
					 uint8_t offset, uint8_t width)
{
	const mvpu_decoder_iova mask = ((mvpu_decoder_iova)(1) << width) - 1;

	return (value >> offset) & mask;
}

static mvpu_decoder_iova encode_iova_bit(mvpu_decoder_iova value,
					 uint8_t offset, uint8_t width)
{
	const mvpu_decoder_iova mask = ((mvpu_decoder_iova)(1) << width) - 1;

	return (value & mask) << offset;
}

static mvpu_decoder_iova clear_iova_bit(mvpu_decoder_iova value, uint8_t offset,
					uint8_t width)
{
	const mvpu_decoder_iova mask = ((mvpu_decoder_iova)(1) << width) - 1;

	return value & ~(mask << offset);
}

static int udpate_data_bit(void *dst, size_t dst_offset, uint8_t dst_bit_offset,
			   mvpu_decoder_iova iova, size_t iova_offset,
			   uint8_t iova_bit_offset, uint8_t bit_length)
{
	mvpu_decoder_iova old_value = 0;

	memcpy(&old_value, dst + dst_offset, sizeof(old_value));

	const mvpu_decoder_iova old_clear =
		clear_iova_bit(old_value, dst_bit_offset, bit_length);

	const mvpu_decoder_iova new_value =
		old_clear |
		encode_iova_bit(decode_iova_bit(iova + iova_offset,
						iova_bit_offset, bit_length),
				dst_bit_offset, bit_length);
	memcpy(dst + dst_offset, &new_value, sizeof(new_value));

	return 0;
}

/* update iova of ref buffer to kva of site buffer */
static int
relocate_memory(const struct mvpu_decoder_memory *ref_buffer_memory_instance,
		size_t id, size_t replace_rule_num,
		struct buffer_replace_rule *replace_rules,
		struct mvpu_decoder_map *buffer_id_to_memory_instance)
{
	for (size_t i = 0; i < replace_rule_num; i++) {
		const struct buffer_replace_rule *replace_rule =
			&replace_rules[i];

		struct mvpu_decoder_memory *site_buffer_memory_instance =
			mvpu_decoder_map_get(buffer_id_to_memory_instance,
					     replace_rule->site_buffer_id);
		if (!site_buffer_memory_instance) {
			MVPU_DECODER_LOG_ERROR(
				"relocate_memor: failed to mvpu_decoder_map_get site_buffer_memory_instance with id(%zu)\n",
				replace_rule->site_buffer_id);
			return -1;
		}

		udpate_data_bit(site_buffer_memory_instance->kva,
				replace_rule->site_offset,
				replace_rule->site_start_bit,
				ref_buffer_memory_instance->iova,
				replace_rule->ref_buffer_offset,
				replace_rule->ref_start_bit,
				replace_rule->bit_length);

		MVPU_DECODER_LOG_DBG(
			"%s: ref buffer id(%zu), iova(%#llx), offset(%zu), start_bit(%hhu)\n",
			__func__,
			id,
			(unsigned long long)ref_buffer_memory_instance->iova,
			replace_rule->ref_buffer_offset,
			replace_rule->ref_start_bit);

		MVPU_DECODER_LOG_DBG(
			"%s: site buffer id(%zu), kva(%p), offset(%zu), start_bit(%hhu) bit_length(%hhu)\n",
			__func__,
			replace_rule->site_buffer_id,
			site_buffer_memory_instance->kva,
			replace_rule->site_offset, replace_rule->site_start_bit,
			replace_rule->bit_length);
	}

	return 0;
}

static int relocate_kernal_argument_value(
	const struct mvpu_decoder_argument_value *argument_value,
	size_t replace_rule_num,
	struct kernel_replace_rule *kernel_replace_rule,
	struct mvpu_decoder_map *buffer_id_to_memory_instance)
{
	for (size_t i = 0; i < replace_rule_num; i++) {
		const struct kernel_replace_rule *replace_rule =
			&kernel_replace_rule[i];

		struct mvpu_decoder_memory *site_buffer_memory_instance =
			mvpu_decoder_map_get(buffer_id_to_memory_instance,
					     replace_rule->site_buffer_id);

		if (!site_buffer_memory_instance) {
			MVPU_DECODER_LOG_ERROR(
				"relocate_kernal_argument_valu: failed to mvpu_decoder_map_get site_buffer_memory_instance with id(%zu)\n",
				replace_rule->site_buffer_id);
			return -1;
		}

		memcpy(site_buffer_memory_instance->kva +
			       replace_rule->site_buffer_offset,
		       argument_value->value_addr +
			       replace_rule->argument_value_offset,
		       replace_rule->replace_size);

		MVPU_DECODER_LOG_DBG(
			"%s: site buffer id(%zu), kva(%p), offset(%zu), replace_size(%zu)\n",
			__func__,
			replace_rule->site_buffer_id,
			site_buffer_memory_instance->kva,
			replace_rule->site_buffer_offset,
			replace_rule->replace_size);
	}

	return 0;
}

static int relocate_system_mem(unsigned long key, void *val, void *ctx)
{
	(void)(key);
	const struct buffer_requirement_priv *buffer_requirement_priv = val;
	struct mvpu_decoder_map *buffer_id_to_memory_instance = ctx;

	struct mvpu_decoder_memory *ref_buffer_memory_instance =
		mvpu_decoder_map_get(buffer_id_to_memory_instance,
				     buffer_requirement_priv->buffer_id);

	if (!ref_buffer_memory_instance) {
		MVPU_DECODER_LOG_ERROR(
			"failed to mvpu_decoder_map_get ref_buffer_memory_instance with id(%zu)\n",
			buffer_requirement_priv->buffer_id);
		return -1;
	}

	if (relocate_memory(ref_buffer_memory_instance,
			    buffer_requirement_priv->buffer_id,
			    buffer_requirement_priv->replace_rule_num,
			    buffer_requirement_priv->replace_rules,
			    buffer_id_to_memory_instance)) {
		MVPU_DECODER_LOG_ERROR(
			"relocate_system_me: failed to relocate_memory id(%zu)\n",
			buffer_requirement_priv->buffer_id);
		return -1;
	}

	return 0;
}

static int
create_job(struct mvpu_decoder_pattern *pattern,
	   const struct mvpu_decoder_system_buffer_info_set *request_info_set,
	   struct mvpu_decoder_job **out_job)
{
	int status = 0;
	struct mvpu_decoder_job_v1 *job = NULL;
	struct mvpu_decoder_map *buffer_id_to_memory_instance = NULL;

	struct mvpu_decoder_pattern_v1 *pattern_v1 =
		(struct mvpu_decoder_pattern_v1 *)pattern;
	const size_t system_buffer_requirement_num =
		pattern_v1->system_buffer_requirement_num;

	if (request_info_set->system_buffer_info_cnt !=
	    system_buffer_requirement_num) {
		MVPU_DECODER_LOG_ERROR(
			"system_buffer_info_cnt(%zu) is not matched(%zu)!\n",
			request_info_set->system_buffer_info_cnt,
			system_buffer_requirement_num);
		status = MVPU_DECODER_ERR_EINVAL;
		goto out;
	}

	buffer_id_to_memory_instance = mvpu_decoer_map_create();
	if (!buffer_id_to_memory_instance) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		status = MVPU_DECODER_ERR_NO_MEM;
		goto out;
	}

	/* snapshot system_buffer_info for this job */
	for (size_t i = 0; i < system_buffer_requirement_num; i++) {
		const size_t id =
			request_info_set->system_buffer_info_v[i].buffer_id;
		struct mvpu_decoder_memory *mvpu_decoder_memory =
			mvpu_malloc(sizeof(*mvpu_decoder_memory));

		if (!mvpu_decoder_memory) {
			MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
			status = MVPU_DECODER_ERR_NO_MEM;
			goto out;
		}

		*mvpu_decoder_memory =
			request_info_set->system_buffer_info_v[i].res;
		if (mvpu_decoder_map_insert(buffer_id_to_memory_instance, id,
					    mvpu_decoder_memory)) {
			MVPU_DECODER_LOG_ERROR(
				"failed to insert buffer_id_to_memory_instance id(%zu)!\n",
				id);
			mvpu_free(mvpu_decoder_memory);
			status = MVPU_DECODER_ERR_NO_MEM;
			goto out;
		}

		MVPU_DECODER_LOG_INFO(
			"create_jo snapshot requirement_info_set: size(%zu), kva(%p), iova(%#llx)\n",
			mvpu_decoder_memory->size, mvpu_decoder_memory->kva,
			(unsigned long long)mvpu_decoder_memory->iova);
	}

	/* init buffer */
	struct mvpu_decoder_map *buffer_id_to_buffer_requirement_priv =
		pattern_v1->buffer_id_to_buffer_requirement_priv;

	status = mvpu_decoder_map_foreach(buffer_id_to_buffer_requirement_priv,
					  init_system_mem_content,
					  buffer_id_to_memory_instance);
	if (status) {
		MVPU_DECODER_LOG_ERROR("failed to init_system_mem_content!\n");
		goto out;
	}

	/* relocate buffer */
	status = mvpu_decoder_map_foreach(buffer_id_to_buffer_requirement_priv,
					  relocate_system_mem,
					  buffer_id_to_memory_instance);
	if (status) {
		MVPU_DECODER_LOG_ERROR("failed to relocate_system_mem!\n");
		goto out;
	}

	job = mvpu_malloc(sizeof(*job));
	if (!job) {
		MVPU_DECODER_LOG_ERROR("failed to alloc memory!\n");
		status = MVPU_DECODER_ERR_NO_MEM;
		goto out;
	}

	*job = (struct mvpu_decoder_job_v1){
		.pattern = pattern_v1,
		.buffer_id_to_memory_instance =
			buffer_id_to_memory_instance, /* transfor ownership to job */
	};
	buffer_id_to_memory_instance = NULL;

	*(struct mvpu_decoder_job_v1 **)out_job = job;

	return 0;

out:
	mvpu_decoder_map_destroy(buffer_id_to_memory_instance, mvpu_free);
	free_job((struct mvpu_decoder_job *)job);

	return status;
}

static void free_job(struct mvpu_decoder_job *job)
{
	if (!job)
		return;

	struct mvpu_decoder_job_v1 *job_v1 = (struct mvpu_decoder_job_v1 *)job;

	mvpu_decoder_map_destroy(job_v1->buffer_id_to_memory_instance,
				 mvpu_free);
	mvpu_free(job_v1);
}

static int update_argument(struct mvpu_decoder_job *job,
			   const struct mvpu_decoder_argument_update_info_set
				   *argument_update_info_set)
{
	int status = 0;
	struct mvpu_decoder_job_v1 *job_v1 = (struct mvpu_decoder_job_v1 *)job;
	struct mvpu_decoder_pattern_v1 *pattern_v1 =
		(struct mvpu_decoder_pattern_v1 *)job_v1->pattern;

	struct mvpu_decoder_map *argument_id_to_argument_info_priv =
		pattern_v1->argument_id_to_argument_info_priv;

	for (size_t i = 0;
	     i < argument_update_info_set->argument_update_info_cnt; i++) {
		const struct mvpu_decoder_argument_update_info
			*argument_update_info =
				&argument_update_info_set
					 ->argument_update_info_v[i];
		const size_t argument_id = argument_update_info->argument_id;

		const struct argument_info_priv *argument_info_priv =
			mvpu_decoder_map_get(argument_id_to_argument_info_priv,
					     argument_id);
		if (!argument_info_priv) {
			MVPU_DECODER_LOG_ERROR(
				"update_argumen: cannot find argument id(%zu)!\n",
				argument_id);
			status = MVPU_DECODER_ERR_EINVAL;
			goto out;
		}

		switch (argument_info_priv->type) {
		case MVPU_DECODER_ARGUMENT_TYPE_IO_BUFFER: {
			const struct mvpu_decoder_memory
				*ref_buffer_memory_instance =
					argument_update_info->data;
			status = relocate_memory(
				ref_buffer_memory_instance,
				argument_info_priv->info.memory_info.buffer_id,
				argument_info_priv->info.memory_info
					.replace_rule_num,
				argument_info_priv->info.memory_info
					.replace_rules,
				job_v1->buffer_id_to_memory_instance);
			if (status) {
				MVPU_DECODER_LOG_ERROR(
					"relocate argument buffer: failed to relocate_memory id(%zu) name(%s)\n",
					argument_info_priv->info.memory_info
						.buffer_id,
					argument_info_priv->info.memory_info
						.name_view);
				goto out;
			}
			break;
		}

		case MVPU_DECODER_ARGUMENT_TYPE_KERNEL_ARGUMENT: {
			const struct mvpu_decoder_argument_value
				*argument_value = argument_update_info->data;
			status = relocate_kernal_argument_value(
				argument_value,
				argument_info_priv->info
					.kernel_argument_value_info
					.replace_rule_num,
				argument_info_priv->info
					.kernel_argument_value_info
					.replace_rules,
				job_v1->buffer_id_to_memory_instance);
			if (status) {
				MVPU_DECODER_LOG_ERROR(
					"relocate argument value: failed to relocate_kernal_argument_value(%s)\n",
					argument_info_priv->info
						.kernel_argument_value_info
						.name_view);
				goto out;
			}
			break;
		}
		}
	}

	return 0;

out:
	return status;
}

static const struct mvpu_decoder_ops pattern_ops_30 = {
	.create_decoder = create_decoder_30,
	.free_decoder = free_decoder,
	.create_pattern = create_pattern,
	.free_pattern = free_pattern,
	.get_pattern_view = get_pattern_view,

	.create_job = create_job,
	.free_job = free_job,
	.update_argument = update_argument,
};

static const struct mvpu_decoder_ops pattern_ops_31_swrgo = {
	.create_decoder = create_decoder_31_swrgo,
	.free_decoder = free_decoder,
	.create_pattern = create_pattern,
	.free_pattern = free_pattern,
	.get_pattern_view = get_pattern_view,

	.create_job = create_job,
	.free_job = free_job,
	.update_argument = update_argument,
};

static const struct mvpu_decoder_ops pattern_ops_31 = {
	.create_decoder = create_decoder_31,
	.free_decoder = free_decoder,
	.create_pattern = create_pattern,
	.free_pattern = free_pattern,
	.get_pattern_view = get_pattern_view,

	.create_job = create_job,
	.free_job = free_job,
	.update_argument = update_argument,
};

/* for module setting */
static struct mvpu_decoder_global mvpu_decoder_global = {
	.d = NULL,
	.decoder_version = MVPU_DECODER_VERSION_UNKNOWN,
};

/* the only interface of decoder */
const struct mvpu_decoder_ops *
mvpu_decoder_get_ops_v1(struct mvpu_decoder_config *config)
{
	mvpu_decoder_global.d = config->dev;
	mvpu_decoder_global.decoder_version = config->decoder_version;

	const struct mvpu_decoder_ops *ops = NULL;

	if (mvpu_decoder_global.decoder_version ==
	    MVPU_DECODER_VERSION_MVPU30) {
		ops = &pattern_ops_30;
	} else if (mvpu_decoder_global.decoder_version ==
		   MVPU_DECODER_VERSION_MVPU31_SWRGO) {
		ops = &pattern_ops_31_swrgo;
	} else if (mvpu_decoder_global.decoder_version ==
		   MVPU_DECODER_VERSION_MVPU31) {
		ops = &pattern_ops_31;
	}

	return ops;
}
