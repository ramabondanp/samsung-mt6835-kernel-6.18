// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

// for hash
#include <linux/hashtable.h>

#include "mmevent_common.h"

bool g_mme_debug_on;
EXPORT_SYMBOL(g_mme_debug_on);

bool g_mme_trace_on;
EXPORT_SYMBOL(g_mme_trace_on);

#define TRACE_STRING_BUFFER_SIZE 512
void _mme_trace_print(char *fmt, ...)
{
	char buf[TRACE_STRING_BUFFER_SIZE];
	va_list args;
	int len;

	va_start(args, fmt);
	len = vsnprintf(buf, TRACE_STRING_BUFFER_SIZE, fmt, args);
	va_end(args);
	if (len >= TRACE_STRING_BUFFER_SIZE) {
		MMEERR("string size %u exceed limit\n", len);
		return;
	}

	_mme_trace_puts(buf);
}
EXPORT_SYMBOL(_mme_trace_print);

struct str_hash_entry {
	unsigned long key;
	char *value;
	struct hlist_node hnode;
};

#define STR_HASH_BITS 10

DECLARE_HASHTABLE(str_hash_table, STR_HASH_BITS);

void str_hash_init(void)
{
	hash_init(str_hash_table);
}
EXPORT_SYMBOL(str_hash_init);

#define MAX_ENTRIES 8192
void str_hash_add(unsigned long key, char *value)
{
	struct str_hash_entry *entry;
	long ret;
	static struct str_hash_entry g_entry[MAX_ENTRIES];
	static unsigned int g_entry_num;

	if (!value)
		return;

	if (g_entry_num >= MAX_ENTRIES) {
		MMEERR("run out of str_hash_entry(%u)", g_entry_num);
		return;
	}

	ret = check_address_readable(value);
	if (ret != 0) {
		MMEERR("invalid value:%llx,ret:%ld", (unsigned long long)value, ret);
		return;
	}

	// may call from mrdump callback, must not sleep, set GFP_ATOMIC
	entry = &g_entry[g_entry_num];
	g_entry_num++;

	entry->key = key;
	entry->value = value;

	MMEINFO("key: %lx, value: %s", key, value);
	hash_add(str_hash_table, &entry->hnode, key);
}
EXPORT_SYMBOL(str_hash_add);

char *str_hash_get(unsigned long key)
{
	struct str_hash_entry *entry;
	char *value = NULL;

	hash_for_each_possible(str_hash_table, entry, hnode, key) {
		if (entry->key == key) {
			value = entry->value;
			break;
		}
	}
	return value;
}
EXPORT_SYMBOL(str_hash_get);

#define MAX_STR_BUFFER_SIZE 163840 //160KB
char *dump_str_hash_to_buffer(unsigned int *buffer_size)
{
	struct str_hash_entry *entry;
	unsigned int bkt;
	static char g_str_buffer[MAX_STR_BUFFER_SIZE];
	unsigned int write_size = 0;

	*buffer_size = 0;
	hash_for_each(str_hash_table, bkt, entry, hnode) {
		if (!is_valid_and_readable(entry->value))
			continue;

		write_size += snprintf(g_str_buffer + write_size, MAX_STR_BUFFER_SIZE - write_size,
			"%lx:%s", entry->key, entry->value);
		write_size++; // for null char
		if (write_size > MAX_STR_BUFFER_SIZE) {
			MMEERR("out of str_buffer, truncate the log");
			break;
		}
		*buffer_size = write_size;
	}
	return g_str_buffer;
}
EXPORT_SYMBOL(dump_str_hash_to_buffer);

#if IS_ENABLED(CONFIG_MODULES)
/* These struct definitions are copied from kernel/module/sysfs.c.
 * Please keep these definitions in sync with sysfs.c when
 * migrating the kernel, otherwise it may cause a kernel error (KE)
 * during bootup.
 */
struct module_sect_attrs {
	struct attribute_group grp;
	struct bin_attribute attrs[];
};

int get_rodata_section_by_name(struct module *mod, const char *section_name, unsigned long *base,
		size_t *size)
{
	const struct bin_attribute *const *bin_attr = NULL;
	unsigned long curr_base = 0;
	unsigned long next_base = 0;

	if (!mod) {
		MMEERR("mod is NULL");
		return -EFAULT;
	}

	if (!mod->sect_attrs) {
		MMEERR("mod->sect_attrs is NULL");
		return -EFAULT;
	}

	for (bin_attr = mod->sect_attrs->grp.bin_attrs; *bin_attr; bin_attr++) {
		if (strcmp((*bin_attr)->attr.name, section_name) == 0)
			curr_base = (unsigned long)((*bin_attr)->private);
	}

	if (curr_base == 0) {
		MMEERR("failed to find section");
		return -ENOENT;
	}

	for (bin_attr = mod->sect_attrs->grp.bin_attrs; *bin_attr; bin_attr++) {
		unsigned long iter_base = (unsigned long)((*bin_attr)->private);

		if (iter_base > curr_base &&
			(next_base == 0 || (iter_base - curr_base) < (next_base - curr_base)))
			next_base = iter_base;
	}

	if (next_base == 0) {
		MMEERR("failed to find section size");
		return -ENOENT;
	}

	*base = curr_base;
	*size = next_base - curr_base;
	MMEMSG("get rodata section %s: 0x%lx, size:%zu", section_name, *base, *size);
	return 0;
}

int get_rodata_section_by_str(struct module *mod, const char *in_code_str, unsigned long *base,
		size_t *size)
{
	const struct bin_attribute *const *bin_attr = NULL;
	unsigned long target_addr = (unsigned long)(in_code_str);
	unsigned long curr_base = 0;
	unsigned long next_base = 0;
	const char *section_name = NULL;

	if (!mod) {
		MMEERR("mod is NULL");
		return -EFAULT;
	}

	if (!mod->sect_attrs) {
		MMEERR("mod->sect_attrs is NULL");
		return -EFAULT;
	}

	for (bin_attr = mod->sect_attrs->grp.bin_attrs; *bin_attr; bin_attr++) {
		unsigned long iter_base = (unsigned long)((*bin_attr)->private);

		if (iter_base <= target_addr &&
			(curr_base == 0 || (target_addr - iter_base) < (target_addr - curr_base))) {
			curr_base = iter_base;
			section_name = (*bin_attr)->attr.name;
		}
	}

	if (curr_base == 0) {
		MMEERR("failed to find section");
		return -ENOENT;
	}

	for (bin_attr = mod->sect_attrs->grp.bin_attrs; *bin_attr; bin_attr++) {
		unsigned long iter_base = (unsigned long)((*bin_attr)->private);

		if (iter_base > curr_base &&
			(next_base == 0 || (iter_base - curr_base) < (next_base - curr_base)))
			next_base = iter_base;
	}

	if (next_base == 0) {
		MMEERR("failed to find section size");
		return -ENOENT;
	}

	*base = curr_base;
	*size = next_base - curr_base;
	MMEMSG("get rodata section %s: 0x%lx, size:%zu", section_name, *base, *size);
	return 0;
}
#else
int get_rodata_section_by_name(struct module */*mod*/, const char */*section_name*/,
		unsigned long */*base*/, size_t */*size*/)
{
	MMEERR("CONFIG_MODULES is not set");
	return -ENOENT;
}

int get_rodata_section_by_str(struct module */*mod*/, const char */*in_code_str*/,
		unsigned long */*base*/, size_t */*size*/)
{
	MMEERR("CONFIG_MODULES is not set");
	return -ENOENT;
}
#endif
EXPORT_SYMBOL(get_rodata_section_by_name);
EXPORT_SYMBOL(get_rodata_section_by_str);
