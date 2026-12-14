/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _SEC_MM_H
#define _SEC_MM_H

#include <linux/mm.h>
#include <linux/page-isolation.h>
#include <linux/pageblock-flags.h>
#include <linux/seq_file.h>

#define GB_TO_PAGES(x) ((x) << (30 - PAGE_SHIFT))
#define K(x) ((x) << (PAGE_SHIFT-10))

static inline void show_val_meminfo(struct seq_file *m,
			const char *str, long size)
{
	char name[17];
	int len = strlen(str);

	if (len <= 15) {
		sprintf(name, "%s:", str);
	} else {
		strncpy(name, str, 15);
		name[15] = ':';
		name[16] = '\0';
	}

	seq_printf(m, "%-16s%8ld kB\n", name, size);
}

static inline bool is_migrate_cma_or_isolate_page(struct page *page)
{
	int migratetype = get_pfnblock_flags_mask(page,
			page_to_pfn(page), MIGRATETYPE_MASK);

	return is_migrate_cma(migratetype) || is_migrate_isolate(migratetype);
}

extern struct ratelimit_state dump_tasks_rs;
#ifdef CONFIG_SEC_MM_DUMP_DMABUF_TASKS
extern struct ratelimit_state dma_buf_tasks_rs;
#endif
extern struct atomic_notifier_head am_app_launch_notifier;
extern bool am_app_launch;
extern unsigned int mmap_readaround_limit;
extern unsigned long sec_mm_low_threshold[MAX_NR_ZONES];

#ifdef CONFIG_RBIN
void wake_rbin_prereclaim(void);
#endif
long try_get_pool_pages(void);

static inline bool file_is_tiny(unsigned long *low_threshold)
{
	struct pglist_data *pgdat = &contig_page_data;
	struct zone *zone;
	int i;

	for (i = 0; i < MAX_NR_ZONES; i++) {
		zone = &pgdat->node_zones[i];
		if (zone_page_state(zone, NR_ZONE_INACTIVE_FILE) +
		    zone_page_state(zone, NR_ZONE_ACTIVE_FILE) < low_threshold[i])
			return true;
	}
	return false;
}

static inline void set_low_threshold(unsigned long *low_threshold)
{
	struct pglist_data *pgdat = &contig_page_data;
	struct zone *zone;
	unsigned long total_pages = totalram_pages();
	unsigned long total_threshold;
	int i;

	if (total_pages > GB_TO_PAGES(4))
		total_threshold = MB_TO_PAGES(500);
	else if (total_pages > GB_TO_PAGES(3))
		total_threshold = MB_TO_PAGES(400);
	else if (total_pages > GB_TO_PAGES(2))
		total_threshold = MB_TO_PAGES(300);
	else
		total_threshold = MB_TO_PAGES(200);

	for (i = 0; i < MAX_NR_ZONES; i++) {
		zone = &pgdat->node_zones[i];
		low_threshold[i] = total_threshold * zone_managed_pages(zone) / total_pages;
	}
}

bool mem_boost_mode_high(void);

void mm_debug_dump_tasks(void);
#ifdef CONFIG_SEC_MM_DUMP_DMABUF_TASKS
void mm_debug_dump_dma_buf_tasks(void);
#endif

void init_lowfile_detect(void);
void exit_lowfile_detect(void);

void init_panic_handler(void);
void exit_panic_handler(void);

void init_sec_mm_debug(void);
void exit_sec_mm_debug(void);

void init_sec_mm_tune(void);
void exit_sec_mm_tune(void);

void init_sec_mm_sysfs(void);
void exit_sec_mm_sysfs(void);

#endif /* _SEC_MM_H */
