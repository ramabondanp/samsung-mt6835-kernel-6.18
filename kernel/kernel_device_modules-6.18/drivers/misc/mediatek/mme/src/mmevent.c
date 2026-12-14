// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include <linux/miscdevice.h>
#include <linux/file.h>
#include <linux/debugfs.h>
#include <linux/uaccess.h>
#include <linux/sysfs.h>
#include <linux/ktime.h>

#if IS_ENABLED(CONFIG_PROC_FS)
#include <linux/proc_fs.h>
#endif

#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
#include <mt-plat/mrdump.h>
#endif

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
#include <mt-plat/aee.h>
#endif

#include "mmevent_print.h"
#include "mmevent.h"

#if IS_ENABLED(CONFIG_MTK_AEE_FEATURE)
#define MMEAEE(fmt, args...) \
	do { \
		char str[256]; \
		if (snprintf(str, 255, "MME:" fmt, ##args) < 0) { \
			pr_err("snprintf error\n"); \
		} \
		aee_kernel_warning_api(__FILE__, __LINE__, \
				DB_OPT_DEFAULT | DB_OPT_FTRACE | \
				DB_OPT_MMPROFILE_BUFFER, \
				str, fmt, ##args); \
		MMEERR(fmt, ##args); \
	} while (0)

#define MMEFATAL(fmt, args...) \
	do { \
		char str[256]; \
		if (snprintf(str, 255, "MME:" fmt, ##args) < 0) { \
			pr_err("snprintf error\n"); \
		} \
		aee_kernel_fatal_api(__FILE__, __LINE__, \
				DB_OPT_DEFAULT | DB_OPT_FTRACE | \
				DB_OPT_MMPROFILE_BUFFER, \
				str, fmt, ##args); \
		MMEERR(fmt, ##args); \
	} while (0)
#else /* !CONFIG_MTK_AEE_FEATURE */
#define MMEAEE(fmt, args...) MMEERR(fmt, ##args)
#define MMEFATAL(fmt, args...) MMEERR(fmt, ##args)
#endif /* CONFIG_MTK_AEE_FEATURE */

DEFINE_SPINLOCK(g_mme_extend_buf_lock);
EXPORT_SYMBOL(g_mme_extend_buf_lock);

char g_mme_extend_buf[EXTEND_STRING_BUFFER_SIZE];
EXPORT_SYMBOL(g_mme_extend_buf);

static bool g_mme_init_buffer;

static struct mme_header_t g_mme_header = {
	.module_number = MME_MODULE_MAX,
	.module_info_size = sizeof(struct mme_module_t),
	.pid_info_size = sizeof(struct pid_info_t),
	.unit_size = sizeof(mme_unit_t),
};

unsigned int g_flag_shifts[MME_DATA_MAX] = {0, 3, 6, 9, 12, 15, 18, 21, 24, 27, 30, 33, 36, 39, 42};
EXPORT_SYMBOL(g_flag_shifts);

const int g_data_size_table[] = {
	0,  // DATA_FLAG_INVALID
	1,  // DATA_FLAG_SIZE_1
	2,  // DATA_FLAG_SIZE_2
	4,  // DATA_FLAG_SIZE_4
	8,  // DATA_FLAG_SIZE_8
	0,  // DATA_FLAG_STACK_REGION_STRING
	FLAG_INT_POINTER_SIZE,  // DATA_FLAG_INT_POINTER
	MME_POINTER_SIZE, // DATA_FLAG_CODE_REGION_STRING
};
EXPORT_SYMBOL(g_data_size_table);

uint8_t *mmevent_log(mme_unit_t timestamp, unsigned int length, mme_unit_t flag,
		unsigned int module, unsigned int type, unsigned int log_level,
		unsigned int log_type)
{
	unsigned int unit_size = MME_UNIT_NUM(length);
	bool condition = (unit_size < MME_MAX_UNIT_NUM) && (g_mme_globals[module].start > 0);
	unsigned int cpu_id;
	bool is_irq;

	if (condition) {
		mme_unit_t *p_ring_buffer = g_mme_ring_buffer[module][type];
		unsigned int index, old_wp, old_wp2, new_wp;
		unsigned int log_units = g_ring_buffer_units[module][type];
		atomic_t *wp = (atomic_t *)&(g_mme_globals[module].write_pointer[type]);

		old_wp = atomic_read(wp);
		do {
			old_wp2 = old_wp;
			new_wp = old_wp + unit_size;
			if (new_wp > log_units) {
				index = 0;
				new_wp = unit_size;
			} else
				index = old_wp;
			old_wp = atomic_cmpxchg(wp, old_wp, new_wp);
		} while (old_wp != old_wp2);

		p_ring_buffer[index] = timestamp;
		p_ring_buffer[index + 1] = (FLAG_HEADER_DATA | flag |
				((mme_unit_t)unit_size << FLAG_UNIT_NUM_OFFSET) |
				((mme_unit_t)log_level << FLAG_LOG_LEVEL_OFFSET));
		if (log_type == LOG_TYPE_CPU_ID) {
			cpu_id = raw_smp_processor_id() & 0xF;
			is_irq = (bool)in_irq();
			p_ring_buffer[index + 1] |= (
				((mme_unit_t)is_irq << FLAG_IRQ_TOKEN_OFFSET) |
				((mme_unit_t)cpu_id << FLAG_CPU_ID_OFFSET));
		}

		return (uint8_t *)&p_ring_buffer[index + MME_HEADER_UNIT_SIZE];
	}

	if (unit_size >= MME_MAX_UNIT_NUM)
		MMEERR("start:%d,unit_size:%d", g_mme_globals[module].start, unit_size);
	return NULL;
}
EXPORT_SYMBOL(mmevent_log);

// ------------------------------ buffer init ---------------------------------------------------

struct mme_section_info_t g_mme_sections[MME_SECTION_MAX];
EXPORT_SYMBOL(g_mme_sections);

unsigned int g_mme_section_count;
EXPORT_SYMBOL(g_mme_section_count);

unsigned int g_ring_buffer_units[MME_MODULE_MAX][MME_BUFFER_INDEX_MAX] = {0};
EXPORT_SYMBOL(g_ring_buffer_units);

mme_unit_t *g_mme_ring_buffer[MME_MODULE_MAX][MME_BUFFER_INDEX_MAX] = {0};
EXPORT_SYMBOL(g_mme_ring_buffer);

struct mme_module_t g_mme_globals[MME_MODULE_MAX] = {0};
EXPORT_SYMBOL(g_mme_globals);

struct mme_module_t g_mme_globals_copy[MME_MODULE_MAX] = {0};
EXPORT_SYMBOL(g_mme_globals_copy);

bool g_print_mme_log[MME_MODULE_MAX] = {true};
EXPORT_SYMBOL(g_print_mme_log);

#define MME_MRDUMP_BUFFER_SIZE (3*1024*1024)
#define MAX_MODULE_BUFFER_SIZE (10*1024*1024)

#if IS_ENABLED(CONFIG_MT_ENG_BUILD) || !IS_ENABLED(CONFIG_MTK_GMO_RAM_OPTIMIZE)
#define MME_DISP_RESERVED_SIZE (\
	65536 +  /* MME_BUFFER_INDEX_0: 4  * (16 * 1024) */ \
	327680 + /* MME_BUFFER_INDEX_1: 20 * (16 * 1024) */ \
	983040 + /* MME_BUFFER_INDEX_2: 60 * (16 * 1024) */ \
	327680 + /* MME_BUFFER_INDEX_3: 20 * (16 * 1024) */ \
	98304 +  /* MME_BUFFER_INDEX_4: 6  * (16 * 1024) */ \
	98304 +  /* MME_BUFFER_INDEX_5: 6  * (16 * 1024) */ \
	163840 + /* MME_BUFFER_INDEX_6: 10 * (16 * 1024) */ \
	16384)   /* MME_BUFFER_INDEX_7: 1  * (16 * 1024) */
#else
#define MME_DISP_RESERVED_SIZE (\
	1024 +  /* MME_BUFFER_INDEX_0: 4  * 256 */ \
	5120 +  /* MME_BUFFER_INDEX_1: 20 * 256 */ \
	15360 + /* MME_BUFFER_INDEX_2: 60 * 256 */ \
	5120 +  /* MME_BUFFER_INDEX_3: 20 * 256 */ \
	1536 +  /* MME_BUFFER_INDEX_4: 6  * 256 */ \
	1536 +  /* MME_BUFFER_INDEX_5: 6  * 256 */ \
	2560 +  /* MME_BUFFER_INDEX_6: 10 * 256 */ \
	256)    /* MME_BUFFER_INDEX_7: 1  * 256 */
#endif

#define MME_MMSYS_RESERVED_SIZE (\
	163840 + /* MME_BUFFER_INDEX_0: 160 * 1024 */ \
	163840)  /* MME_BUFFER_INDEX_2: 160 * 1024 */

#define MME_VIDEO_RESERVED_SIZE 0
#define MME_CAMERA_RESERVED_SIZE 0
#define MME_TEST_RESERVED_SIZE 0

struct dbg_buffer_header_t {
	char version_string[8];
	int version_number;
	int section_max;
	int section_record_size;
};

struct section_record_t {
	char ko_name[20];
	char section_name[20];
	unsigned long long section_base_addr;
};

#define MME_SECTION_HEADER_SIZE (\
	sizeof(struct dbg_buffer_header_t) + \
	sizeof(struct section_record_t) * MME_SECTION_MAX)

#define MME_RESERVED_SIZE (\
	MME_SECTION_HEADER_SIZE + \
	MME_DISP_RESERVED_SIZE + \
	MME_MMSYS_RESERVED_SIZE + \
	MME_VIDEO_RESERVED_SIZE + \
	MME_CAMERA_RESERVED_SIZE + \
	MME_TEST_RESERVED_SIZE)

#if IS_ENABLED(CONFIG_MT_ENG_BUILD) || !IS_ENABLED(CONFIG_MTK_GMO_RAM_OPTIMIZE)
#define DBG_BUFFER_INIT_SIZE (2560 * 1024)
#else
#define DBG_BUFFER_INIT_SIZE (384 * 1024)
#endif

static_assert(DBG_BUFFER_INIT_SIZE >= MME_RESERVED_SIZE,
		"DBG_BUFFER_INIT_SIZE too small");

struct section_record_t *g_section_record;
unsigned int g_section_record_pos;
char *g_mrdump_buffer;
char *g_dbg_buffer;
unsigned int g_dbg_buffer_pos;
static struct pid_info_t *g_pid_buffer;

/* mutex to protect:
 * - g_mme_sections
 * - g_mme_section_count
 * - g_section_record
 * - g_section_record_pos
 * - g_ring_buffer_units
 * - g_mme_ring_buffer
 * - g_mme_globals
 * - g_mme_init_buffer
 * - g_dbg_buffer
 * - g_dbg_buffer_pos
 * - g_dump_buffer
 * - g_dump_callback_table
 * - g_mrdump_buffer
 * - g_pid_buffer
 * - g_log_iter
 * - g_log_data
 */
DEFINE_MUTEX(g_mme_mutex);

static bool mme_init_buffer_locked(void)
{
#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
	unsigned long va;
	unsigned long pa;
#endif

	if (g_mme_init_buffer)
		return true;

	if (!g_dbg_buffer) {
		int ver_str_len;
		struct dbg_buffer_header_t header;

		g_dbg_buffer_pos = 0;
		g_dbg_buffer = kzalloc(DBG_BUFFER_INIT_SIZE, GFP_KERNEL);

		if (!g_dbg_buffer) {
			MMEERR("Failed to allocate g_dbg_buffer");
			return false;
		}

		ver_str_len = snprintf(header.version_string,
				sizeof(header.version_string), "%s", MME_VERSION_STRING);
		if (ver_str_len < 0 || ver_str_len >= sizeof(header.version_string)) {
			MMEERR("snprintf failed or version_string overflow!");
			return false;
		}
		header.version_number = MME_VERSION_NUMBER;
		header.section_max = MME_SECTION_MAX;
		header.section_record_size = sizeof(struct section_record_t);
		memcpy(g_dbg_buffer, &header, sizeof(struct dbg_buffer_header_t));

		g_section_record = (struct section_record_t *)(
				g_dbg_buffer + sizeof(struct dbg_buffer_header_t));
		g_section_record_pos = 0;
		g_dbg_buffer_pos = MME_SECTION_HEADER_SIZE;

#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
		va = (unsigned long)g_dbg_buffer;
		pa = __pa_nodebug(va);

		mrdump_mini_add_extra_file(va, pa, DBG_BUFFER_INIT_SIZE, "MME_DEBUG");
		if (!g_mrdump_buffer) {
			g_mrdump_buffer = kzalloc(MME_MRDUMP_BUFFER_SIZE, GFP_KERNEL);
			if (!g_mrdump_buffer)
				MMEERR("Failed to allocate g_mrdump_buffer");
		}
#endif
	}

	if (!g_pid_buffer) {
		g_pid_buffer = kcalloc(MAX_PID_COUNT, sizeof(struct pid_info_t), GFP_KERNEL);
		if (!g_pid_buffer) {
			MMEERR("ERROR: allocate memory for pid_buffer failed");
			return false;
		}
	}

	g_mme_init_buffer = true;
	return true;
}

int mme_register_section(struct module *mod, const char *section_name, const char *in_code_str)
{
	unsigned long section_base_addr = 0;
	size_t section_size = 0;
	int ret;
	int str_len;
	struct mme_section_info_t *section_info;
	struct section_record_t *section_record;

	if (!mod) {
		MMEERR("mod is NULL");
		return -EFAULT;
	}

	if (!section_name || section_name[0] == '\0') {
		ret = get_rodata_section_by_str(mod, in_code_str, &section_base_addr, &section_size);
		if (ret) {
			MMEERR("get_rodata_section_by_str failed: %d", ret);
			return ret;
		}
	} else {
		ret = get_rodata_section_by_name(mod, section_name, &section_base_addr, &section_size);
		if (ret) {
			MMEERR("get_rodata_section_by_name failed: %d", ret);
			return ret;
		}
	}

	mutex_lock(&g_mme_mutex);

	if (g_mme_section_count >= MME_SECTION_MAX) {
		MMEERR("section register overflow");
		mutex_unlock(&g_mme_mutex);
		return -ENOMEM;
	}
	section_info = &g_mme_sections[g_mme_section_count];

	if (!mme_init_buffer_locked()) {
		MMEERR("mme_init_buffer_locked failed");
		mutex_unlock(&g_mme_mutex);
		return -EFAULT;
	}

	section_info->ko_name = mod->name;
	section_info->section_name = section_name;
	section_info->section_base_addr = section_base_addr;
	section_info->section_size = section_size;
	section_info->core_size = mod->mem[MOD_TEXT].size;
	section_info->init_size = mod->mem[MOD_INIT_TEXT].size;
	g_mme_section_count++;

	section_record = &g_section_record[g_section_record_pos];
	str_len = snprintf(section_record->ko_name,
		sizeof(section_record->ko_name), "%s", mod->name);
	if (str_len < 0 || str_len >= sizeof(section_record->ko_name)) {
		MMEERR("snprintf failed or ko_name overflow!");
		mutex_unlock(&g_mme_mutex);
		return -EFAULT;
	}
	str_len = snprintf(section_record->section_name,
		sizeof(section_record->section_name), "%s", section_name);
	if (str_len < 0 || str_len >= sizeof(section_record->section_name)) {
		MMEERR("snprintf failed or section_name overflow!");
		mutex_unlock(&g_mme_mutex);
		return -EFAULT;
	}
	section_record->section_base_addr = section_base_addr;
	g_section_record_pos++;

	mutex_unlock(&g_mme_mutex);

	MMEMSG("register section: %s, base: 0x%lx, size: %zu",
			mod->name, section_base_addr, section_size);

	return 0;
}
EXPORT_SYMBOL(mme_register_section);

bool mme_register_buffer(unsigned int module, char *module_buf_name, unsigned int type,
		unsigned int module_buf_size)
{
	if (module >= MME_MODULE_MAX || type >= MME_BUFFER_INDEX_MAX ||
		module_buf_size < RESERVE_BUFFER_UNITS * MME_UNIT_SIZE ||
		module_buf_size < MME_MAX_UNIT_NUM ||
		module_buf_size > MAX_MODULE_BUFFER_SIZE || !module_buf_name) {
		MMEERR("register fail, module:%d, type:%d, module_buf_size:%d, module_buf_name:%s",
				module, type, module_buf_size,
				!module_buf_name ? "NULL" : module_buf_name);
		return false;
	}

	mutex_lock(&g_mme_mutex);

	if (!mme_init_buffer_locked()) {
		MMEERR("mme_init_buffer_locked failed");
		mutex_unlock(&g_mme_mutex);
		return false;
	}

	if (g_mme_ring_buffer[module][type]) {
		MMEERR("Duplicate register buf, module:%d, type:%d, module_buf_size:%d, module_buf_name:%s",
				module, type, module_buf_size, module_buf_name);
		mutex_unlock(&g_mme_mutex);
		return false;
	}

	MMEMSG("module:%d,module_buf_name:%s,type:%d,module_buf_size:%d, g_dbg_buffer_pos:%d",
			module, module_buf_name, type, module_buf_size, g_dbg_buffer_pos);

	if (g_dbg_buffer_pos + module_buf_size <= DBG_BUFFER_INIT_SIZE) {
		g_mme_ring_buffer[module][type] = (mme_unit_t *)(g_dbg_buffer + g_dbg_buffer_pos);
		g_mme_globals[module].buffer_start_pos[type] = g_dbg_buffer_pos + 1;
		g_dbg_buffer_pos += module_buf_size;
	} else {
#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
		unsigned long va;
		unsigned long pa;
		char module_aee_name[256];
		int ret;
#endif

		MMEAEE("mme register too many buffers");

		g_mme_ring_buffer[module][type] = kzalloc(module_buf_size, GFP_KERNEL);

		if (!g_mme_ring_buffer[module][type]) {
			MMEERR("Failed to allocate memory for ring buffer\n");
			mutex_unlock(&g_mme_mutex);
			return false;
		}

#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC)
		va = (unsigned long)g_mme_ring_buffer[module][type];
		pa = __pa_nodebug(va);

		ret = snprintf(module_aee_name, sizeof(module_aee_name), "MME_%s", module_buf_name);
		if (ret < 0 || ret >= (sizeof(module_aee_name)-1)) {
			MMEERR("module aee name snprintf error, ret:%d", ret);
			mutex_unlock(&g_mme_mutex);
			return false;
		}
		mrdump_mini_add_extra_file(va, pa, g_mme_globals[module].buffer_bytes[type], module_aee_name);
#endif
	}

	g_mme_globals[module].module = module;
	memset(g_mme_globals[module].module_buffer_name[type], 0, MME_MODULE_NAME_LEN);
	if (module_buf_name)
		memcpy(g_mme_globals[module].module_buffer_name[type], module_buf_name,
				MIN(strlen(module_buf_name), (MME_MODULE_NAME_LEN-1)));
	atomic_set((atomic_t *)&(g_mme_globals[module].write_pointer[type]), 0);
	g_mme_globals[module].buffer_bytes[type] = module_buf_size;
	g_mme_globals[module].buffer_units[type] = module_buf_size / MME_UNIT_SIZE;
	g_ring_buffer_units[module][type] = g_mme_globals[module].buffer_units[type] -
										RESERVE_BUFFER_UNITS;

	g_print_mme_log[module] = true;
	g_mme_globals[module].enable = 1;

	mutex_unlock(&g_mme_mutex);

	return true;
}
EXPORT_SYMBOL(mme_register_buffer);

void mme_clear_buffer(unsigned int module, unsigned int type)
{
	if (module >= MME_MODULE_MAX || type >= MME_BUFFER_INDEX_MAX) {
		MMEERR("fail, module:%d, type:%d",
				module, type);
		return;
	}

	mutex_lock(&g_mme_mutex);
	if (!g_mme_globals[module].enable) {
		mutex_unlock(&g_mme_mutex);
		return;
	}

	if (!g_mme_ring_buffer[module][type]) {
		MMEERR("src buffer is not registered, module: %d, type: %d",
				module, type);
		mutex_unlock(&g_mme_mutex);
		return;
	}

	memset(g_mme_ring_buffer[module][type], 0,
			g_mme_globals[module].buffer_units[type] * MME_UNIT_SIZE);
	atomic_set((atomic_t *)&(g_mme_globals[module].write_pointer[type]), 0);

	mutex_unlock(&g_mme_mutex);
}
EXPORT_SYMBOL(mme_clear_buffer);

void mme_snapshot_buffer(unsigned int module, unsigned int src_type, unsigned int dst_type)
{
	mme_unit_t *src_buffer;
	mme_unit_t *dst_buffer;
	unsigned int src_units;
	unsigned int dst_units;
	unsigned int src_wp;
	unsigned int *dst_wp;
	unsigned int copy_seek;
	unsigned int copy_size;

	if (module >= MME_MODULE_MAX || src_type >= MME_BUFFER_INDEX_MAX ||
		dst_type >= MME_BUFFER_INDEX_MAX) {
		MMEERR("fail, module:%d, src_type:%d, dst_type:%d",
				module, src_type, dst_type);
		return;
	}

	// can not sleep inside mme_snapshot_buffer
	//mutex_lock(&g_mme_mutex);

	if (!g_mme_globals[module].enable) {
		//mutex_unlock(&g_mme_mutex);
		return;
	}

	src_buffer = g_mme_ring_buffer[module][src_type];
	src_units = g_mme_globals[module].buffer_units[src_type];
	src_wp = atomic_read((atomic_t *)&(g_mme_globals[module].write_pointer[src_type]));
	if (!src_buffer || src_units == 0) {
		MMEERR("src buffer is not registered, module: %d, src_type: %d",
				module, src_type);
		//mutex_unlock(&g_mme_mutex);
		return;
	}

	dst_buffer = g_mme_ring_buffer[module][dst_type];
	dst_units = g_mme_globals[module].buffer_units[dst_type];
	dst_wp = &g_mme_globals[module].write_pointer[dst_type];
	if (!dst_buffer || dst_units == 0) {
		MMEERR("src buffer is not registered, module: %d, dst_type: %d",
				module, dst_type);
		//mutex_unlock(&g_mme_mutex);
		return;
	}

	*dst_wp = 0;
	if (dst_units >= src_units) {
		copy_seek = src_wp;
		copy_size = src_units - src_wp;
		memcpy(&dst_buffer[*dst_wp], &src_buffer[copy_seek], copy_size * MME_UNIT_SIZE);
		*dst_wp += copy_size;

		copy_seek = 0;
		copy_size = src_wp;
		memcpy(&dst_buffer[*dst_wp], &src_buffer[copy_seek], copy_size * MME_UNIT_SIZE);
		*dst_wp += copy_size;
	} else if (src_wp >= dst_units) {
		copy_seek = src_wp - dst_units;
		copy_size = dst_units;
		memcpy(&dst_buffer[*dst_wp], &src_buffer[copy_seek], copy_size * MME_UNIT_SIZE);
		*dst_wp += copy_size;
	} else {
		copy_size = dst_units - src_wp;
		copy_seek = src_units - copy_size;
		memcpy(&dst_buffer[*dst_wp], &src_buffer[copy_seek], copy_size * MME_UNIT_SIZE);
		*dst_wp += copy_size;

		copy_seek = 0;
		copy_size = src_wp;
		memcpy(&dst_buffer[*dst_wp], &src_buffer[copy_seek], copy_size * MME_UNIT_SIZE);
		*dst_wp += copy_size;
	}

	//mutex_unlock(&g_mme_mutex);
}
EXPORT_SYMBOL(mme_snapshot_buffer);

static void mme_release_all_buffer(void)
{
	unsigned int module, type;

	mutex_lock(&g_mme_mutex);

	mme_log_pause();

	if (g_dbg_buffer) {
		vfree(g_dbg_buffer);
		g_dbg_buffer = 0;
		g_dbg_buffer_pos = 0;
	}

	for (module=0; module<MME_MODULE_MAX; module++) {
		for (type=0; type<MME_BUFFER_INDEX_MAX; type++) {
			if (g_mme_ring_buffer[module][type]) {
				if (g_mme_globals[module].buffer_start_pos[type] == 0)
					vfree(g_mme_ring_buffer[module][type]);
				else
					g_mme_globals[module].buffer_start_pos[type] = 0;

				g_mme_ring_buffer[module][type] = 0;
				g_ring_buffer_units[module][type] = 0;
				atomic_set((atomic_t *)&(g_mme_globals[module].write_pointer[type]), 0);
				g_mme_globals[module].buffer_bytes[type] = 0;
				g_mme_globals[module].buffer_units[type] = 0;
			}
		}
	}

	mme_log_start();

	mutex_unlock(&g_mme_mutex);
}

void mme_module_pause(unsigned int module)
{
	atomic_t *start = (atomic_t *)&(g_mme_globals[module].start);

	MMEINFO("before pause, module:%d,start:%d",
			module, atomic_read(start));
	atomic_dec(start);
}
EXPORT_SYMBOL(mme_module_pause);

void mme_log_pause(void)
{
	unsigned int module;

	for (module = 0; module < MME_MODULE_MAX; module++)
		mme_module_pause(module);
}
EXPORT_SYMBOL(mme_log_pause);

void mme_module_start(unsigned int module)
{
	atomic_t *start = (atomic_t *)&(g_mme_globals[module].start);

	atomic_inc(start);
}
EXPORT_SYMBOL(mme_module_start);

void mme_log_start(void)
{
	unsigned int module;

	for (module = 0; module < MME_MODULE_MAX; module++)
		mme_module_start(module);
}
EXPORT_SYMBOL(mme_log_start);

// -------------------------------------- Register Dump callback -----------------------------------
#define MME_MODULE_DUMP_SIZE (1024*6)

static char *g_dump_buffer[MME_MODULE_MAX] = {0};
static mme_dump_callback g_dump_callback_table[MME_MODULE_MAX] = {0};

void mme_register_dump_callback(unsigned int module, mme_dump_callback func)
{
	mutex_lock(&g_mme_mutex);

	MMEMSG("module:%d", module);
	if (module >= MME_MODULE_MAX) {
		MMEERR("unsupport module:%d", module);
		mutex_unlock(&g_mme_mutex);
		return;
	}
	g_dump_callback_table[module] = func;
	if (!g_dump_buffer[module]) {
		g_dump_buffer[module] = kzalloc(MME_MODULE_DUMP_SIZE, GFP_KERNEL);
		if (!g_dump_buffer[module])
			MMEERR("Failed to allocate memory for g_dump_buffer,module:%d", module);
	}

	mutex_unlock(&g_mme_mutex);
}
EXPORT_SYMBOL(mme_register_dump_callback);
// ---------------------------------------- Dump section -------------------------------------------

#define MME_DUMP_BLOCK_SIZE (1024*4)
#define STRING_BUFFER_LEN 1024
#define INVALIDE_EVENT -1
#define SUCCESS 1

static unsigned char g_mme_dump_block[MME_DUMP_BLOCK_SIZE];

static unsigned int mme_fill_dump_block(void *p_src, void *p_dst, unsigned int *p_src_pos,
	unsigned int *p_dst_pos, unsigned int src_size, unsigned int dst_size)
{
	unsigned int src_left = src_size - *p_src_pos;
	unsigned int dst_left = dst_size - *p_dst_pos;

	if (!p_src || !p_dst)
		return 0;

	if ((src_left == 0) || (dst_left == 0))
		return 0;

	if (src_left < dst_left) {
		memcpy(((unsigned char *)p_dst) + *p_dst_pos,
			((unsigned char *)p_src) + *p_src_pos, src_left);
		*p_src_pos += src_left;
		*p_dst_pos += src_left;
		return src_left;
	}

	memcpy(((unsigned char *)p_dst) + *p_dst_pos,
		((unsigned char *)p_src) + *p_src_pos, dst_left);
	*p_src_pos += dst_left;
	*p_dst_pos += dst_left;
	return dst_left;
}

static bool check_log_flag(mme_unit_t flag, unsigned int *p_code_region_num,
		unsigned int *p_error_token)
{
	unsigned int unit_size = (flag & FLAG_UNIT_NUM_MASK) >> FLAG_UNIT_NUM_OFFSET;
	unsigned int cpu_id = (flag & FLAG_CPU_ID_MASK) >> FLAG_CPU_ID_OFFSET;
	unsigned int log_level = (flag & FLAG_LOG_LEVEL_MASK) >> FLAG_LOG_LEVEL_OFFSET;
	unsigned int data_size = MME_FMT_SIZE + MME_PID_SIZE;
	unsigned int data_unit_size = 0;
	unsigned int code_region_num = 0;
	unsigned int stack_region_num = 0;
	unsigned int i = 0;

	if((flag & FLAG_HEADER_DATA_MASK) != FLAG_HEADER_DATA) {
		MMEINFO("invalid flag header, flag:%lld", flag);
		*p_error_token = INVALID_FLAG_HEADER;
		return false;
	}

	if (cpu_id >= MME_CPU_ID_MAX) {
		MMEMSG("invalid flag cpu id, flag:%lld, cpu_id:%d", flag, cpu_id);
		*p_error_token = INVALID_MODULE_TOKEN;
		return false;
	}

	if (unit_size < (MME_HEADER_UNIT_SIZE +
			DIV_ROUND_UP((MME_FMT_SIZE + MME_PID_SIZE), MME_UNIT_SIZE))) {
		MMEMSG("invalid unit_size, unit_size:%d", unit_size);
		*p_error_token = INVALID_SMALL_UNIT_SIZE;
		return false;
	}

	if (log_level >= LOG_LEVEL_MAX) {
		MMEMSG("invalid flag log level, flag:%lld", flag);
		*p_error_token = INVALID_LOG_LEVEL;
		return false;
	}

	for (i = 0; i < MME_DATA_MAX; i++) {
		unsigned int shift = g_flag_shifts[i];
		unsigned int type = (flag >> shift) & 0x7;

		if (type == DATA_FLAG_INVALID)
			break;

		if (type == DATA_FLAG_CODE_REGION_STRING)
			code_region_num++;

		if (type == DATA_FLAG_STACK_REGION_STRING)
			stack_region_num++;

		data_size += g_data_size_table[type];
	}

	data_unit_size = MME_UNIT_NUM(data_size);

	if ((stack_region_num == 0 && unit_size != data_unit_size) ||
		unit_size < data_unit_size) {
		MMEERR("invalid unit_size, unit_size:%d, data_unit_size:%d, stack_region_num:%d",
				unit_size, data_unit_size, stack_region_num);
		*p_error_token = INVALID_MISMATCH_UNIT_SIZE;
		return false;
	}

	*p_code_region_num = code_region_num;
	return true;
}

static bool is_valid_index(unsigned int index, mme_unit_t *p_ring_buffer, unsigned int buffer_units)
{
	unsigned int i;
	mme_unit_t sum = 0;

	if (index >= (buffer_units - MME_HEADER_UNIT_SIZE)) {
		MMEERR("invalid index %d,buffer_units:%d", index, buffer_units);
		return false;
	}

	if (p_ring_buffer[index] == 0 && p_ring_buffer[index + 1] == 0) {
		for (i = index + 2; i < MIN(buffer_units, index + 20); i++)
			sum += p_ring_buffer[i];

		return (sum != 0);
	}
	return true;
}

/**
 * @p_src: source buffer
 * @p_dst: destination buffer
 * @src_size: size of source buffer
 * @dst_size: size of destination buffer
 * @p_total_pos: file position
 * @p_region_base: total buffer size in front
 * @p_dst_pos: current position in destination buffer
 */
static void mme_dump_buffer(void *p_src, void *p_dst, unsigned int src_size, unsigned int dst_size,
		unsigned int *p_total_pos, unsigned int *p_region_base, unsigned int *p_dst_pos)
{
	unsigned int src_pos = 0;

	if (*p_total_pos < (*p_region_base + src_size)) {
		src_pos = *p_total_pos - *p_region_base;

		mme_fill_dump_block(p_src,
					p_dst,
					&src_pos, p_dst_pos,
					src_size,
					dst_size);
		*p_total_pos = *p_region_base + src_size;
	}
	*p_region_base += src_size;
}

static void get_pid_info(mme_unit_t *p_ring_buffer, unsigned int buffer_units,
		struct pid_info_t *p_pid_buffer, unsigned int *p_pid_count)
{
	uint8_t *p = NULL;
	mme_unit_t flag = 0, time=0;
	unsigned int code_region_num = 0, unit_size = 0, index=0, flag_error_token = 0;
	unsigned int pid, pid_index, i, data_size = 0;
	char *p_str;
	int ret;

	for (index = 0; index < buffer_units;) {
		if (!(is_valid_index(index, p_ring_buffer, buffer_units))) {
			MMEINFO("invalid index, index:%d,buffer_units:%d", index, buffer_units);
			break;
		}

		time = p_ring_buffer[index];
		flag = p_ring_buffer[index + 1];
		unit_size = (flag & FLAG_UNIT_NUM_MASK) >> FLAG_UNIT_NUM_OFFSET;

		if (time == 0 || ((index + unit_size) >= buffer_units) ||
				!check_log_flag(flag, &code_region_num, &flag_error_token)) {
			index += 1;
			MMEINFO("invalid event, index:%d,unit_size:%d,buffer_units:%d",
					index, unit_size, buffer_units);
			continue;
		}

		p = (uint8_t *)&p_ring_buffer[index + MME_HEADER_UNIT_SIZE];
		pid = *((unsigned int *)p);

		for (pid_index = 0; pid_index < *p_pid_count; pid_index++) {
			if (p_pid_buffer[pid_index].pid == pid)
				break;
		}
		if (pid_index == *p_pid_count && *p_pid_count < MAX_PID_COUNT) {
			struct task_struct *task;
			unsigned int cpu_id = (flag & FLAG_CPU_ID_MASK) >> FLAG_CPU_ID_OFFSET;

			p_pid_buffer[pid_index].pid = pid;
			if (pid == 0) {
				memset(p_pid_buffer[pid_index].name, 0, TASK_COMM_LEN);
				ret = sprintf(p_pid_buffer[pid_index].name, "swapper/%d", cpu_id);
				if (ret < 0)
					MMEERR("pid buf name sprintf error,ret:%d", ret);
			} else {
				rcu_read_lock();
				task = find_task_by_vpid(pid);
				if (task != NULL)
					get_task_comm(p_pid_buffer[pid_index].name, task);
				rcu_read_unlock();
			}

			MMEINFO("pid:%d, pid_name:%s", pid, p_pid_buffer[pid_index].name);
			*p_pid_count += 1;
		}

		p +=  MME_PID_SIZE; // PID
		data_size = MME_PID_SIZE;
		// format
		p_str = *((char **)p);
		if (!is_valid_and_readable(p_str)) {
			MMEERR("invalid format p_str, index:%d, p_str:%llx", index, (unsigned long long)p_str);
			index += 2;
			continue;
		}
		MMEINFO("format addr:%p, format:%s, len:%zu,index:%d,unit_size:%d,flag:%llx",
				p_str, p_str, strlen(p_str), index, unit_size, flag);

		if (!str_hash_get((unsigned long)p_str))
			str_hash_add((unsigned long)p_str, p_str);

		data_size += MME_FMT_SIZE;
		p += MME_FMT_SIZE;

		if (code_region_num == 0) {
			index += unit_size;
			continue;
		}

		// dump code region string data
		for (i=0; i< MME_DATA_MAX; i++) {
			unsigned int shift = g_flag_shifts[i];
			unsigned int type = (flag >> shift) & 0x7;
			int type_size = g_data_size_table[type];

			if (type == DATA_FLAG_INVALID)
				break;

			if (type == DATA_FLAG_CODE_REGION_STRING) {
				p_str = *((char **)p);
				if (is_valid_and_readable(p_str)) {
					MMEINFO("str data addr:%llx, str data:%s, len:%zu",
							(unsigned long long)p_str, p_str, strlen(p_str));

					if (!str_hash_get((unsigned long)p_str))
						str_hash_add((unsigned long)p_str, p_str);
				} else {
					MMEERR("invalid p_str, index:%d, p_str:%llx, unit_size:%d, i:%d",
							index, (unsigned long long)p_str, unit_size, i);
				}
			}

			if (type == DATA_FLAG_STACK_REGION_STRING) {
				int max_length = (unit_size - MME_HEADER_UNIT_SIZE) * MME_UNIT_SIZE - data_size;

				max_length = MIN(max_length, MAX_STACK_STR_SIZE);
				p_str = (char *)p;
				type_size = MME_POINTER_SIZE;
				p_str += type_size;

				while (*p_str != '\0' && type_size < max_length) {
					type_size += 1;
					p_str += 1;
				}
				if (type_size == max_length && *p_str != '\0') {
					MMEERR("invalid stack str,index:%d,type_size:%d,unit_size:%d,data_size:%d,i:%d",
							index, type_size, unit_size, data_size, i);
					break;
				}
				type_size = ALIGN_4_BYTES(type_size + 1);
			}

			data_size += type_size;
			p += type_size;
		}

		index += unit_size;
		MMEINFO("END, data_size = %d, unit size = %d, index:%d",
				data_size, unit_size, index);
	}
}

static void mme_init_process_info(struct pid_info_t *p_pid_buffer, unsigned int *p_pid_count)
{
	unsigned int module, type;

	for (module=0; module<MME_MODULE_MAX; module++) {
		if (g_mme_globals[module].enable) {
			for (type=0; type<MME_BUFFER_INDEX_MAX; type++) {
				get_pid_info(g_mme_ring_buffer[module][type], g_mme_globals[module].buffer_units[type],
							p_pid_buffer, p_pid_count);
			}
		}
	}
}

static void mme_init_android_time(void)
{
	struct tm tm;
	struct timespec64 tv = { 0 };

	g_mme_header.kernel_time = sched_clock();
	ktime_get_real_ts64(&tv);
	time64_to_tm(tv.tv_sec, 0, &tm);

	g_mme_header.android_time.year = tm.tm_year + 1900;
	g_mme_header.android_time.month = tm.tm_mon + 1;
	g_mme_header.android_time.day = tm.tm_mday;
	g_mme_header.android_time.hour = tm.tm_hour;
	g_mme_header.android_time.minute = tm.tm_min;
	g_mme_header.android_time.second = tm.tm_sec;
	g_mme_header.android_time.microsecond = (unsigned int)(tv.tv_nsec / 1000);
}

struct section_iter {
	int section_idx;
	size_t offset;
};

static size_t mme_collect_seciton_strings(char *buffer, size_t buf_size, struct section_iter *iter)
{
	size_t len = 0;
	int str_len = 0;
	char str_buf[512];

	for (; iter->section_idx < g_mme_section_count; iter->section_idx++) {
		unsigned long base = g_mme_sections[iter->section_idx].section_base_addr;
		size_t section_size = g_mme_sections[iter->section_idx].section_size;
		u32 core_size = g_mme_sections[iter->section_idx].core_size;
		u32 init_size = g_mme_sections[iter->section_idx].init_size;
		size_t offset = iter->offset;

		MMEINFO("base:0x%px section_size:%zu core_size:%d init_size:%d",
				(void *)base, section_size, core_size, init_size);

		while (offset < section_size) {
			size_t i;
			bool str_valid = false;
			long ret;

			ret = check_address_readable((void *)(base + offset));
			if (ret != 0) {
				MMEERR("Invalid access: base=0x%lx offset=%zu, ret:%ld",
						base, offset, ret);
				break;
			}

			for (i = offset; i < section_size; i++) {
				ret = check_address_readable((void *)(base + i));
				if (ret != 0) {
					MMEERR("Invalid access in inner loop: base=0x%lx i=%zu, ret:%ld",
							base, i, ret);
					break;
				}
				// find end of string
				if (((const char *)base)[i] == '\0') {
					str_valid = true;
					break;
				}
			}

			// if string is not valid
			if (!str_valid) {
				offset = i + 1;
				MMEERR("string is not valid, drop this string");
				continue;
			}

			str_len = snprintf(str_buf, sizeof(str_buf),
						"[ko]:%s [section]:%s [str]:0x%lx:%s",
						g_mme_sections[iter->section_idx].ko_name,
						g_mme_sections[iter->section_idx].section_name,
						(unsigned long)((const char *)base + offset),
						(const char *)base + offset);

			if (str_len > buf_size || str_len >= sizeof(str_buf)) {
				offset = i + 1;
				MMEERR("snprintf overflow, drop this string");
				continue;
			}

			// buf_size is not enough, break iteration
			if (len + str_len > buf_size) {
				iter->offset = offset;
				return len;
			}

			memcpy(buffer + len, str_buf, str_len);
			len += str_len;
			offset = i + 1;
		}
		offset = 0;
		iter->offset = 0;
	}
	iter->section_idx = g_mme_section_count;
	iter->offset = 0;
	return len;
}

static void mme_get_dump_buffer(unsigned int start, void *p_block_buf, unsigned int block_buf_size,
		unsigned int *p_copy_size, bool is_mrdump, struct section_iter *iter)
{
	unsigned int total_pos = start;
	unsigned int total_index = 0;
	unsigned int block_pos = 0;
	unsigned int region_base = 0;
	unsigned int module, type;
	unsigned int pid_count = 0;
	static char *g_str_buffer;
	static unsigned int g_str_buffer_size;
	// If is_hwr is true, mme_get_dump_buffer is called after a reboot.
	// Therefore, skip certain dump processes since this information
	// is no longer available.
	bool is_hwr = (iter != NULL);

	*p_copy_size = 0;
	if (!p_block_buf || block_buf_size==0) {
		MMEERR("ERROR: NULL p_block_buf, p_block_buf:%p, block_buf_size:%u",
				p_block_buf, block_buf_size);
		return;
	}

	if (total_pos == 0) {
		unsigned int dump_size = 0;

		mme_init_android_time();

		if (!is_hwr) {
			mme_init_process_info(g_pid_buffer, &pid_count);
			g_mme_header.pid_number = ALIGN(pid_count, 4);

			g_str_buffer = dump_str_hash_to_buffer(&g_str_buffer_size);
			if (!g_str_buffer || g_str_buffer_size == 0) {
				MMEERR("ERROR: dump_str_hash_to_buffer failed, str_buffer:%p, str_buffer_size:%u",
					g_str_buffer, g_str_buffer_size);
				return;
			}
		}

		for (module=0; module<MME_MODULE_MAX; module++) {
			if (g_mme_globals[module].enable) {
				if (g_dump_callback_table[module] && !is_hwr) {
					if (g_dump_buffer[module]) {
						dump_size = 0;
						memset(g_dump_buffer[module], 0, MME_MODULE_DUMP_SIZE);
						g_dump_callback_table[module](g_dump_buffer[module],
								MME_MODULE_DUMP_SIZE, &dump_size);
						g_mme_globals[module].module_dump_bytes = ALIGN(dump_size, 16);
						MMEMSG("module:%d,dump_size:%d", module, dump_size);
					}

				}
			}
		}
	}

	*p_copy_size = block_buf_size;

	mme_dump_buffer(&g_mme_header, p_block_buf, sizeof(g_mme_header),
					block_buf_size, &total_pos, &region_base, &block_pos);
	if (block_pos == block_buf_size)
		return;

	// copy g_mme_globals to g_mme_globals_copy for make sure write_pointer is atomic
	memcpy(&g_mme_globals_copy, &g_mme_globals, sizeof(g_mme_globals_copy));
	for (module = 0; module < MME_MODULE_MAX; module++) {
		for (type = 0; type < MME_BUFFER_INDEX_MAX; type++) {
			g_mme_globals_copy[module].write_pointer[type] =
				atomic_read((atomic_t *)&(g_mme_globals[module].write_pointer[type]));
		}
	}
	mme_dump_buffer(&g_mme_globals_copy, p_block_buf, sizeof(g_mme_globals),
					block_buf_size, &total_pos, &region_base, &block_pos);
	if (block_pos == block_buf_size)
		return;

	mme_dump_buffer(g_pid_buffer, p_block_buf, g_mme_header.pid_number * sizeof(struct pid_info_t),
					block_buf_size, &total_pos, &region_base, &block_pos);
	if (block_pos == block_buf_size)
		return;

	for (module=0; module<MME_MODULE_MAX; module++) {
		if (g_mme_globals[module].enable) {
			mme_dump_buffer(g_dump_buffer[module], p_block_buf, g_mme_globals[module].module_dump_bytes,
							block_buf_size, &total_pos, &region_base, &block_pos);
			if (block_pos == block_buf_size)
				return;

			// If is_mrdump = true, there is no need to dump the contents of g_mme_ring_buffer.
			if (!is_mrdump) {
				for (type=0; type<MME_BUFFER_INDEX_MAX; type++) {
					MMEINFO("module=%d,type=%d,total_index:0x%x,region_base:0x%x,block_pos:0x%x",
							module, type, total_index, region_base, block_pos);
					mme_dump_buffer(g_mme_ring_buffer[module][type], p_block_buf,
							g_mme_globals[module].buffer_bytes[type],
							block_buf_size, &total_pos, &region_base, &block_pos);
					if (block_pos == block_buf_size)
						return;
				}
			}
		}
	}

	// dump mme section header
	mme_dump_buffer(g_dbg_buffer, p_block_buf, MME_SECTION_HEADER_SIZE,
					block_buf_size, &total_pos, &region_base, &block_pos);
	if (block_pos == block_buf_size)
		return;

	if (!is_hwr) {
		MMEINFO("str_buffer:%p, str_buffer_size:%u", g_str_buffer, g_str_buffer_size);
		mme_dump_buffer(g_str_buffer, p_block_buf, g_str_buffer_size,
				block_buf_size, &total_pos, &region_base, &block_pos);
		if (block_pos == block_buf_size)
			return;
	} else {
		char *buf = (char *)p_block_buf + block_pos;
		size_t buf_size = block_buf_size > block_pos ?
				block_buf_size - block_pos : 0;
		unsigned int len = 0;

		if (buf_size > 0)
			len = mme_collect_seciton_strings(buf, buf_size, iter);
		*p_copy_size = block_pos + len;
		return;
	}
	*p_copy_size = block_pos;
}

static ssize_t mmevent_dbgfs_buffer_read(struct file *file, char __user *buf,
	size_t size, loff_t *ppos)
{
	unsigned int copy_size = 0;
	unsigned int total_copy = 0;
	unsigned long addr;

	mutex_lock(&g_mme_mutex);

	if (!g_mme_init_buffer) {
		MMEERR("RingBuffer is not initialized");
		mutex_unlock(&g_mme_mutex);
		return -EFAULT;
	}

	if (*ppos == 0)
		mme_log_pause();

	MMEINFO("size=%ld ppos=%lld", (unsigned long)size, *ppos);
	while (size > 0) {
		addr = (unsigned long)g_mme_dump_block;
		memset(g_mme_dump_block, 0, MME_DUMP_BLOCK_SIZE);
		mme_get_dump_buffer(*ppos, g_mme_dump_block, MME_DUMP_BLOCK_SIZE,
				&copy_size, false, NULL);
		if (copy_size == 0) {
			mme_log_start();
			break;
		}
		if (size >= copy_size) {
			size -= copy_size;
		} else {
			copy_size = size;
			size = 0;
		}

		if (copy_to_user(buf + total_copy, (void *)addr, copy_size)) {
			MMEERR("fail to copytouser total_copy=%u", total_copy);
			break;
		}
		*ppos += copy_size;
		total_copy += copy_size;
	}

	mutex_unlock(&g_mme_mutex);

	return total_copy;
}

static ssize_t mmevent_dbgfs_hwr_read(struct file *file, char __user *buf, size_t size,
		loff_t *ppos)
{
	struct section_iter *iter = file->private_data;
	char *str_buffer;
	unsigned int copy_size = 0;

	if (!iter || size == 0)
		return 0;

	mutex_lock(&g_mme_mutex);

	if (iter->section_idx >= g_mme_section_count) {
		mutex_unlock(&g_mme_mutex);
		return 0;
	}

	MMEMSG("ppos:%lld size:%zu", *ppos, size);

	str_buffer = vmalloc(size);
	if (!str_buffer) {
		MMEERR("vmalloc failed");
		mutex_unlock(&g_mme_mutex);
		return -ENOMEM;
	}

	mme_get_dump_buffer(*ppos, str_buffer, size, &copy_size, true, iter);

	if (copy_size == 0) {
		vfree(str_buffer);
		mutex_unlock(&g_mme_mutex);
		return 0;
	}

	if (copy_to_user(buf, str_buffer, copy_size)) {
		MMEERR("copy_to_user failed");
		vfree(str_buffer);
		mutex_unlock(&g_mme_mutex);
		return -EFAULT;
	}

	*ppos += copy_size;
	vfree(str_buffer);
	mutex_unlock(&g_mme_mutex);
	return copy_size;
}

static int mmevent_dbgfs_hwr_open(struct inode *inode, struct file *file)
{
	struct section_iter *iter = kzalloc(sizeof(struct section_iter), GFP_KERNEL);

	if (!iter)
		return -ENOMEM;
	file->private_data = iter;
	return 0;
}

static int mmevent_dbgfs_hwr_release(struct inode *inode, struct file *file)
{
	kfree(file->private_data);
	return 0;
}

void mmevent_mrdump_buffer(unsigned long *vaddr, unsigned long *size);
void mmevent_mrdump_buffer(unsigned long *vaddr, unsigned long *size)
{
	unsigned int copy_size = 0;

	// can not sleep inside mrdump callback
	//mutex_lock(&g_mme_mutex);

	MMEMSG("mrdump +");
	if (!g_mme_init_buffer) {
		MMEERR("RingBuffer is not initialized");
		//mutex_unlock(&g_mme_mutex);
		return;
	}

	if (!g_mrdump_buffer) {
		MMEERR("g_mrdump_buffer is not create");
		//mutex_unlock(&g_mme_mutex);
		return;
	}

	mme_log_pause();

	*vaddr = (unsigned long)g_mrdump_buffer;
	mme_get_dump_buffer(0, g_mrdump_buffer, MME_MRDUMP_BUFFER_SIZE,
			&copy_size, true, NULL);
	*size = copy_size;
	MMEMSG("mrdump - size:%lu", *size);

	mme_log_start();

	//mutex_unlock(&g_mme_mutex);
}

// ------------------------------- Driver Section ---------------------------------------------
/* Debug FS begin */
static struct dentry *g_p_debug_fs_dir;
static struct dentry *g_p_debug_fs_buffer;
static struct dentry *g_p_debug_fs_hwr;

#if IS_ENABLED(CONFIG_PROC_FS)
static struct proc_dir_entry *g_p_proc_fs_dir;
static struct proc_dir_entry *g_p_proc_fs_buffer;
static struct proc_dir_entry *g_p_proc_fs_hwr;
#endif

static void process_dbg_cmd(char *cmd)
{
	unsigned long value;

	MMEMSG("cmd:%s", cmd);
	if (strncmp(cmd, "mme_debug_on:", 13) == 0) {
		char *p = (char *)cmd + 13;

		if (kstrtoul(p, 10, &value) == 0 && 0 != value)
			g_mme_debug_on = 1;
		else
			g_mme_debug_on = 0;
		MMEMSG("mme_log_on=%d\n", g_mme_debug_on);
	} else if (strncmp(cmd, "mme_trace_on:", 13) == 0) {
		char *p = (char *)cmd + 13;

		if (kstrtoul(p, 10, &value) == 0 && 0 != value)
			g_mme_trace_on = 1;
		else
			g_mme_trace_on = 0;
		MMEMSG("mme_trace_on=%d\n", g_mme_trace_on);
	} else if (strncmp(cmd, "mme_print_debug:", 16) == 0) {
		char *p = (char *)cmd + 16;

		if (kstrtoul(p, 10, &value) == 0 && 0 != value)
			g_mme_print_debug = 1;
		else
			g_mme_print_debug = 0;
		MMEMSG("mme_print_debug=%d\n", g_mme_print_debug);
	} else if (strncmp(cmd, "switch_kernel_log:", 18) == 0) {
		char *p = (char *)cmd + 18;
		char *mme_log_str = NULL;
		unsigned long is_kernel_log = 0;
		unsigned long module = 0;

		p += strspn(p, " ");
		mme_log_str = strchr(p, ' ');
		MMEMSG("p:%s, mme_log_str:%s", p, mme_log_str);
		if (mme_log_str) {
			*mme_log_str = '\0';
			if (kstrtoul(p, 10, &module) == 0 && module < MME_MODULE_MAX) {
				if (kstrtoul(mme_log_str + 1, 10, &is_kernel_log) == 0 && is_kernel_log < 100)
					g_print_mme_log[module] = is_kernel_log ? false : true;
			}
		}
		MMEMSG("switch_kernel_log, module:%lu, is_kernel_log:%lu", module, is_kernel_log);
	} else {
		MMEMSG("invalid mme debug command: %s\n",
			cmd != NULL ? cmd : "(empty)");
	}
}

static long mmevent_ioctl(struct file *file, unsigned int cmd,
	unsigned long arg)
{
	return 0;
}

static int mmevent_release(struct inode *inode, struct file *file)
{
	return 0;
}

static int mmevent_open(struct inode *inode, struct file *file)
{
	return 0;
}

static ssize_t mmevent_read(struct file *file, char __user *data, size_t len, loff_t *ppos)
{
	return 0;
}

static ssize_t mmevent_write(struct file *file, const char __user *data, size_t len, loff_t *ppos)
{
	ssize_t ret;
	size_t length = len;
	char cmd_buf[128];

	if (length > 127)
		length = 127;
	ret = length;

	if (copy_from_user(&cmd_buf, data, length))
		return -EFAULT;

	cmd_buf[length] = 0;
	process_dbg_cmd(cmd_buf);

	return ret;
}

const struct file_operations mmevent_fops = {
	.owner = THIS_MODULE,
	.unlocked_ioctl = mmevent_ioctl,
	.open = mmevent_open,
	.release = mmevent_release,
	.read = mmevent_read,
	.write = mmevent_write,
};

static const struct file_operations mmevent_dbgfs_buffer_fops = {
	.read = mmevent_dbgfs_buffer_read,
	.llseek = generic_file_llseek,
};

static const struct file_operations mmevent_dbgfs_hwr_fops = {
	.open = mmevent_dbgfs_hwr_open,
	.release = mmevent_dbgfs_hwr_release,
	.read = mmevent_dbgfs_hwr_read,
	.llseek = generic_file_llseek,
};

#if IS_ENABLED(CONFIG_PROC_FS)
static const struct proc_ops mmevent_proc_buffer_fops = {
	.proc_read  = mmevent_dbgfs_buffer_read,
	.proc_lseek = generic_file_llseek,
};

static const struct proc_ops mmevent_proc_hwr_fops = {
	.proc_open = mmevent_dbgfs_hwr_open,
	.proc_release = mmevent_dbgfs_hwr_release,
	.proc_read = mmevent_dbgfs_hwr_read,
	.proc_lseek = generic_file_llseek,
};
#endif

struct miscdevice *g_mme_dev;

static int mmevent_probe(void)
{
	int ret = 0;

	g_p_debug_fs_dir = debugfs_create_dir("mme", NULL);
	if (g_p_debug_fs_dir) {
		g_p_debug_fs_buffer =
			debugfs_create_file("buffer", 0400,
								g_p_debug_fs_dir, NULL,
								&mmevent_dbgfs_buffer_fops);
		g_p_debug_fs_hwr =
			debugfs_create_file("hwr", 0400,
								g_p_debug_fs_dir, NULL,
								&mmevent_dbgfs_hwr_fops);
	}

#if IS_ENABLED(CONFIG_PROC_FS)
	g_p_proc_fs_dir = proc_mkdir("mme", NULL);
	if (g_p_proc_fs_dir) {
		g_p_proc_fs_buffer =
			proc_create("buffer", 0400,
						g_p_proc_fs_dir,
						&mmevent_proc_buffer_fops);
		g_p_proc_fs_hwr =
			proc_create("hwr", 0400,
						g_p_proc_fs_dir,
						&mmevent_proc_hwr_fops);
	}
#endif

	g_mme_dev = kzalloc(sizeof(*g_mme_dev), GFP_KERNEL);
	if (!g_mme_dev)
		return -ENOMEM;

#if IS_ENABLED(CONFIG_MTK_AEE_IPANIC) && IS_ENABLED(CONFIG_MTK_MME_SUPPORT)
		mrdump_set_extra_dump(AEE_EXTRA_FILE_MME, mmevent_mrdump_buffer);
#endif

	g_mme_dev->minor = MISC_DYNAMIC_MINOR;
	g_mme_dev->name = "mme";
	g_mme_dev->fops = &mmevent_fops;
	g_mme_dev->parent = NULL;
	ret = misc_register(g_mme_dev);
	if (ret) {
		MMEERR("mme: failed to register misc device.\n");
		kfree(g_mme_dev);
		g_mme_dev = NULL;
		return ret;
	}
	mme_log_start();
	str_hash_init();
	return 0;
}

static int __init mme_init(void)
{
	mmevent_probe();
	return 0;
}

static void __exit mme_exit(void)
{
	mme_release_all_buffer();
}

/* Driver specific end */
module_init(mme_init);
module_exit(mme_exit);
MODULE_AUTHOR("Zhongchao Xia <zhongchao.xia@mediatek.com>");
MODULE_DESCRIPTION("MME Driver");
MODULE_LICENSE("GPL");
