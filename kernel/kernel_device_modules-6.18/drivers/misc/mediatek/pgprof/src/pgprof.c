// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (C) 2025 MediaTek Inc.
 */

#include <linux/module.h>
#include <linux/types.h>
#include <linux/tracepoint.h>
#include <linux/mm.h>
#include <linux/mmzone.h>
//#include <linux/cma.h>
#include <linux/vmalloc.h>
#include <linux/huge_mm.h>
#include <linux/sched/clock.h>
#include <linux/ktime.h>
#include <inc/pgprof.h>
#include <linux/scatterlist.h>
#include <linux/limits.h>
#include <linux/math.h>

#define MAX_ORDER	(MAX_PAGE_ORDER + 1)

/*************** memory allocation experiment ****************/

#define TOTAL_ALLOC_SIZE (1 * 1024 * 1024 * 1024) // 1GB
static int sizes[] = {64, 128, 256, 512, 1024, 2048};
static int num_sizes = sizeof(sizes) / sizeof(sizes[0]);

static int get_kmalloc_status(int sz, char *buf, int offset)
{
	int copied = offset;
	int i = 0, j, loops = num_sizes;
	void **ptr_array;
	unsigned long long start, end;

	if (sz != 0) {
		for (; i < num_sizes; i++ ) {
			if (sz == sizes[i]) {
				break;
			}
		}

		/* sz is invalid */
		if (i == num_sizes) {
			copied += snprintf(buf + copied, PAGE_SIZE - copied,
					"%s: invalid sz:%d\n", __func__, sz);
			return copied;
		}
		loops = i + 1;
	}

	for (; i < loops; i++) {
		int size = sizes[i];
		int num_allocs = TOTAL_ALLOC_SIZE / size;

		//copied += snprintf(buf + copied, PAGE_SIZE - copied,
		//		"kmalloc with size %d bytes\n", size);
		ptr_array = kvmalloc_array(num_allocs, sizeof(void *), GFP_KERNEL);
		if (!ptr_array) {
			copied += snprintf(buf + copied, PAGE_SIZE - copied,
					"%s: failed to allocate pointer array for size %d bytes\n",
					__func__, size);
			return copied;
		}

		start = sched_clock();
		for (j = 0; j < num_allocs; j++) {
			ptr_array[j] = kmalloc(size, GFP_KERNEL);
			if (!ptr_array[j]) {
				break;
			}
		}
		end = sched_clock();

		/* Terminated earily */
		if (j != num_allocs) {
			num_allocs = j;
		}

		/* Release allocated memory */
		for (j = 0; j < num_allocs; j++) {
			kfree(ptr_array[j]);
		}
		kvfree(ptr_array);

		/* Dump information */
		if (num_allocs != 0) {
			copied += snprintf(buf + copied, PAGE_SIZE - copied,
				"Time for kmalloc(%5d): Total %10llu ns: Avg %4llu ns: %9d times\n",
				size, end - start, (end - start) / num_allocs, num_allocs);
		}
	}

	return copied;
}

static int get_kzalloc_status(int sz, char *buf, int offset)
{
	int copied = offset;
	int i = 0, j, loops = num_sizes;
	void **ptr_array;
	unsigned long long start, end;

	if (sz != 0) {
		for (; i < num_sizes; i++ ) {
			if (sz == sizes[i]) {
				break;
			}
		}

		/* sz is invalid */
		if (i == num_sizes) {
			copied += snprintf(buf + copied, PAGE_SIZE - copied,
					"%s: invalid sz:%d\n", __func__, sz);
			return copied;
		}
		loops = i + 1;
	}

	for (; i < loops; i++) {
		int size = sizes[i];
		int num_allocs = TOTAL_ALLOC_SIZE / size;

		//copied += snprintf(buf + copied, PAGE_SIZE - copied,
		//		"kzalloc with size %d bytes\n", size);
		ptr_array = kvmalloc_array(num_allocs, sizeof(void *), GFP_KERNEL);
		if (!ptr_array) {
			copied += snprintf(buf + copied, PAGE_SIZE - copied,
					"%s: failed to allocate pointer array for size %d bytes\n",
					__func__, size);
			return copied;
		}

		start = sched_clock();
		for (j = 0; j < num_allocs; j++) {
			ptr_array[j] = kzalloc(size, GFP_KERNEL);
			if (!ptr_array[j]) {
				break;
			}
		}
		end = sched_clock();

		/* Terminated earily */
		if (j != num_allocs) {
			num_allocs = j;
		}

		/* Release allocated memory */
		for (j = 0; j < num_allocs; j++) {
			kfree(ptr_array[j]);
		}
		kvfree(ptr_array);

		/* Dump information */
		if (num_allocs != 0) {
			copied += snprintf(buf + copied, PAGE_SIZE - copied,
				"Time for kzalloc(%5d): Total %10llu ns: Avg %4llu ns: %9d times\n",
				size, end - start, (end - start) / num_allocs, num_allocs);
		}
	}

	return copied;
}

static int get_alloc_page_status(char *buf, int offset)
{
	int copied = offset;
	int j;
	struct page **pg_array;
	unsigned long long start, end;
	int num_allocs = TOTAL_ALLOC_SIZE / PAGE_SIZE;

	//copied += snprintf(buf + copied, PAGE_SIZE - copied,
	//		"Buddy allocation with size %lu bytes\n", PAGE_SIZE);
	pg_array = kvmalloc_array(num_allocs, sizeof(struct page *), GFP_KERNEL);
	if (!pg_array) {
		copied += snprintf(buf + copied, PAGE_SIZE - copied,
				"%s: failed to allocate pointer array for size %lu bytes\n",
				__func__, PAGE_SIZE);
		return copied;
	}

	start = sched_clock();
	for (j = 0; j < num_allocs; j++) {
		pg_array[j] = alloc_page(GFP_KERNEL);
		if (!pg_array[j]) {
			break;
		}
	}
	end = sched_clock();

	/* Terminated earily */
	if (j != num_allocs) {
		num_allocs = j;
	}

	/* Release allocated memory */
	for (j = 0; j < num_allocs; j++) {
		__free_page(pg_array[j]);
	}
	kvfree(pg_array);

	/* Dump information */
	if (num_allocs != 0) {
		copied += snprintf(buf + copied, PAGE_SIZE - copied,
			"Time for order-0 page allocation(%5lu): Total %10llu ns: Avg %4llu ns: %9d times\n",
			PAGE_SIZE, end - start, (end - start) / num_allocs, num_allocs);
	}

	return copied;
}

static int get_memory_allocation(char *buf, const struct kernel_param *kp)
{
	int retval = 0;

	retval = get_kmalloc_status(0, buf, retval);
	retval = get_kzalloc_status(0, buf, retval);
	retval = get_alloc_page_status(buf, retval);

	return retval;
}

static const struct kernel_param_ops mem_alloc_param_ops = {
	.get = &get_memory_allocation,
};
module_param_cb(test_mem_alloc, &mem_alloc_param_ops, NULL, 0400);

static int kzalloc_2048_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kzalloc_status(2048, buf, 0);
}
static const struct kernel_param_ops kzalloc_2048_param_ops = {
	.get = &kzalloc_2048_allocation,
};
module_param_cb(prof_kzalloc_2048, &kzalloc_2048_param_ops, NULL, 0400);

static int kzalloc_1024_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kzalloc_status(1024, buf, 0);
}
static const struct kernel_param_ops kzalloc_1024_param_ops = {
	.get = &kzalloc_1024_allocation,
};
module_param_cb(prof_kzalloc_1024, &kzalloc_1024_param_ops, NULL, 0400);

static int kzalloc_512_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kzalloc_status(512, buf, 0);
}
static const struct kernel_param_ops kzalloc_512_param_ops = {
	.get = &kzalloc_512_allocation,
};
module_param_cb(prof_kzalloc_512, &kzalloc_512_param_ops, NULL, 0400);

static int kzalloc_256_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kzalloc_status(256, buf, 0);
}
static const struct kernel_param_ops kzalloc_256_param_ops = {
	.get = &kzalloc_256_allocation,
};
module_param_cb(prof_kzalloc_256, &kzalloc_256_param_ops, NULL, 0400);

static int kzalloc_128_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kzalloc_status(128, buf, 0);
}
static const struct kernel_param_ops kzalloc_128_param_ops = {
	.get = &kzalloc_128_allocation,
};
module_param_cb(prof_kzalloc_128, &kzalloc_128_param_ops, NULL, 0400);

static int kzalloc_64_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kzalloc_status(64, buf, 0);
}
static const struct kernel_param_ops kzalloc_64_param_ops = {
	.get = &kzalloc_64_allocation,
};
module_param_cb(prof_kzalloc_64, &kzalloc_64_param_ops, NULL, 0400);

static int kmalloc_2048_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kmalloc_status(2048, buf, 0);
}
static const struct kernel_param_ops kmalloc_2048_param_ops = {
	.get = &kmalloc_2048_allocation,
};
module_param_cb(prof_kmalloc_2048, &kmalloc_2048_param_ops, NULL, 0400);

static int kmalloc_1024_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kmalloc_status(1024, buf, 0);
}
static const struct kernel_param_ops kmalloc_1024_param_ops = {
	.get = &kmalloc_1024_allocation,
};
module_param_cb(prof_kmalloc_1024, &kmalloc_1024_param_ops, NULL, 0400);

static int kmalloc_512_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kmalloc_status(512, buf, 0);
}
static const struct kernel_param_ops kmalloc_512_param_ops = {
	.get = &kmalloc_512_allocation,
};
module_param_cb(prof_kmalloc_512, &kmalloc_512_param_ops, NULL, 0400);

static int kmalloc_256_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kmalloc_status(256, buf, 0);
}
static const struct kernel_param_ops kmalloc_256_param_ops = {
	.get = &kmalloc_256_allocation,
};
module_param_cb(prof_kmalloc_256, &kmalloc_256_param_ops, NULL, 0400);

static int kmalloc_128_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kmalloc_status(128, buf, 0);
}
static const struct kernel_param_ops kmalloc_128_param_ops = {
	.get = &kmalloc_128_allocation,
};
module_param_cb(prof_kmalloc_128, &kmalloc_128_param_ops, NULL, 0400);

static int kmalloc_64_allocation(char *buf, const struct kernel_param *kp)
{
	return get_kmalloc_status(64, buf, 0);
}
static const struct kernel_param_ops kmalloc_64_param_ops = {
	.get = &kmalloc_64_allocation,
};
module_param_cb(prof_kmalloc_64, &kmalloc_64_param_ops, NULL, 0400);

/*************** dcache experiment ****************/

#define DEFAULT_CACHELINE_SIZE	(0x40)
#define DEFAULT_CACHELINE_MASK	(~(DEFAULT_CACHELINE_SIZE - 1))

static noinline void invalidate_dcache(unsigned long start, unsigned long end)
{
#if 0
	unsigned long base;

	base = start & DEFAULT_CACHELINE_MASK;

	for (; base < end; base += DEFAULT_CACHELINE_SIZE)
		asm volatile ("dc ivac, %0" :: "r" (base) : "memory");

	asm volatile("dsb sy" : : : "memory");
#else

	/* From /arch/arm64/mm/cache.S, SYM_FUNC_START(__pi_dcache_inval_poc) */
	asm volatile (
	"	mrs	x3, ctr_el0\n"			// read CTR
	"	nop\n"
	"	ubfm	x3, x3, #16, #19\n"		// cache line size encoding
	"	mov	x2, #4\n"			// bytes per word
	"	lsl	x2, x2, x3\n"			// actual cache line size
	"	sub	x3, x2, #1\n"
	"	tst	%1, x3\n"			// end cache line aligned?
	"	bic	%1, %1, x3\n"
	"	b.eq	1f\n"
	"	dc	civac, %1\n"			// clean & invalidate D / U line
	"1:	tst	%0, x3\n"			// start cache line aligned?
	"	bic	%0, %0, x3\n"
	"	b.eq	2f\n"
	"	dc	civac, %0\n"			// clean & invalidate D / U line
	"	b	3f\n"
	"2:	dc	ivac, %0\n"			// invalidate D / U line
	"3:	add	%0, %0, x2\n"
	"	cmp	%0, %1\n"
	"	b.lo	2b\n"
	"	dsb	sy\n"
	:: "r" (start), "r" (end)
	: "cc", "x2", "x3");

#endif
}
static noinline void clean_dcache(unsigned long start, unsigned long end)
{
	/* From /arch/arm64/mm/cache.S, SYM_FUNC_START(__pi_dcache_clean_poc), CONFIG_ARM64_WORKAROUND_CLEAN_CACHE=y */
	asm volatile (
	"	mrs	x3, ctr_el0\n"			// read CTR
	"	nop\n"
	"	ubfm	x3, x3, #16, #19\n"		// cache line size encoding
	"	mov	x2, #4\n"			// bytes per word
	"	lsl	x2, x2, x3\n"			// actual cache line size
	"	sub	x3, x2, #1\n"
	"	bic	%1, %1, x3\n"
	"1:	dc	cvac, %0\n"			// clean D / U line
	"	add	%0, %0, x2\n"
	"	cmp	%0, %1\n"
	"	b.lo	1b\n"
	"	dsb	sy\n"
	:: "r" (start), "r" (end)
	: "cc", "x2", "x3");
}
#undef DEFAULT_CACHELINE_MASK
#undef DEFAULT_CACHELINE_SIZE

/* invalidate_dcache test */
#define TARGET_CPU (4)
#define TOTAL_TEST_LOOP	(1000)
#define TEST_LOOP  (100)
#define TEST_BLOCK  (10 * 1024 * 1024)
#define TEST_SIZE  (TEST_LOOP * TEST_BLOCK)
#define PAGES_PER_BLOCK  TEST_BLOCK / PAGE_SIZE
#define PAGES_PER_TEST  TEST_SIZE / PAGE_SIZE
#define TEST_MAGIC (0x12345678)

static void *test_mem;
static s64 time_elapsed[TOTAL_TEST_LOOP];
static struct sg_table table;
static int orders[] = {9, 4, 3, 2, 1, 0};
//static DEFINE_SPINLOCK(dcache_lock);

static unsigned long calc_stddev(u64 sum, u64 mean, unsigned int loop_cnt)
{
	int i;
	u64 sq_sum = 0;

	for (i = 0; i < loop_cnt; i++)
		sq_sum += (time_elapsed[i] - mean) * (time_elapsed[i] - mean);

	return int_sqrt64(sq_sum / loop_cnt);
}

static int output_result(char *buf, int offset, u64 time_used_total,
		unsigned int loop_cnt, u64 min_time_used, u64 max_time_used)
{
	int copied = offset;
	u64 stddev_val;

	stddev_val = calc_stddev(time_used_total, time_used_total/loop_cnt, loop_cnt);
	copied += snprintf(buf + copied, PAGE_SIZE - copied,
				" %8llu %5llu %5llu %8llu %5d %8llu\n",
				time_used_total/loop_cnt, min_time_used, max_time_used,
				time_used_total, loop_cnt, stddev_val);

	return copied;
}

/* This code has a filename of aed-debug.c and is written in C */
static bool test_mem_check(bool write, unsigned int magic)
{
	int j;
	unsigned int val;
	bool ret = true;

	if (!test_mem) {
		pr_info("%s test_mem invalid\n", __func__);
		return false;
	} else {
		if (write) {
			pr_info("%s write test_mem 0x%px, size=0x%x(magic=0x%x)\n", __func__, test_mem, TEST_SIZE, magic);
			for (j = 0; j < TEST_SIZE; j += 4)
				*(volatile unsigned int *)(test_mem + j) = magic;
		}

		pr_info("%s read test_mem check(magic=0x%x)\n", __func__, magic);
		for (j = 0; j < TEST_SIZE; j += 4) {
			val = *(volatile unsigned int *)(test_mem + j);
			if (val != magic) {
				pr_warn("%s failed at 0x%px, expect=0x%x but val=0x%x\n",
					__func__, test_mem + j, magic, val);
				ret = false;
			}
		}
	}
	return ret;
}

static void set_test_mem(unsigned long start, unsigned long size, unsigned int magic)
{
	int j;

	for (j = 0; j < size; j += 4)
		*(volatile unsigned int *)(start + j) = magic;
}

static void map_page_to_sgl(struct scatterlist *sgl, int nents, void *addr, int order)
{
	struct scatterlist *sg = sgl;
	struct page *page;
	int i;
	unsigned long addr_l = (unsigned long)addr;

	for (i = 0; i < nents; i++) {
		page = vmalloc_to_page((void *)addr_l);
		sg_set_page(sg, page, (PAGE_SIZE << order), 0);
		sg = sg_next(sg);
		addr_l += (PAGE_SIZE << order);
	}
}

static int dcache_inval_test_by_sg(char *buf, int offset, int order)
{
	int copied = offset;
	unsigned long addr;
	struct scatterlist *sgl, *sg;
	int k;
	unsigned int i, loop_cnt;
	ktime_t kt;
	u64 time_used, time_used_total;
	u64 min_time_used = U64_MAX, max_time_used = 0;

	loop_cnt = 0;
	time_used_total = 0;
	copied += snprintf(buf + copied, PAGE_SIZE - copied, "%6d", order);

	sgl = table.sgl;

loop_again:

	for (i = 0; i < TEST_SIZE; i = i + TEST_BLOCK) {
		addr = (unsigned long)test_mem + i;

		/* cache in */
		set_test_mem(addr, TEST_BLOCK, TEST_MAGIC);

		map_page_to_sgl(sgl, (PAGES_PER_BLOCK >> order), (void *)addr, order);

		preempt_disable();
		kt = ktime_get();
		for_each_sg(sgl, sg, (PAGES_PER_BLOCK >> order), k) {
			invalidate_dcache(addr, addr + (PAGE_SIZE << order));
			addr = (unsigned long)addr + (PAGE_SIZE << order);
		}
		kt = ktime_sub(ktime_get(), kt);
		preempt_enable();
		time_used = ktime_to_us(kt);

		time_used_total += time_used;
		time_elapsed[loop_cnt] = time_used;
		loop_cnt++;

		if (time_used > max_time_used)
			max_time_used = time_used;

		if (time_used < min_time_used)
			min_time_used = time_used;
	}

	if (loop_cnt == TOTAL_TEST_LOOP)
		copied = output_result(buf, copied, time_used_total, TOTAL_TEST_LOOP, min_time_used, max_time_used);
	else
		goto loop_again;

	return copied;
}

static int dcache_clean_test_by_sg(char *buf, int offset, int order)
{
	int copied = offset;
	unsigned long addr;
	struct scatterlist *sgl, *sg;
	int k;
	unsigned int i, loop_cnt;
	ktime_t kt;
	u64 time_used, time_used_total;
	u64 min_time_used = U64_MAX, max_time_used = 0;

	loop_cnt = 0;
	time_used_total = 0;
	copied += snprintf(buf + copied, PAGE_SIZE - copied, "%6d", order);

	sgl = table.sgl;

loop_again:

	for (i = 0; i < TEST_SIZE; i = i + TEST_BLOCK) {
		addr = (unsigned long)test_mem + i;

		/* cache in */
		set_test_mem(addr, TEST_BLOCK, TEST_MAGIC);

		map_page_to_sgl(sgl, (PAGES_PER_BLOCK >> order), (void *)addr, order);

		preempt_disable();
		kt = ktime_get();
		for_each_sg(sgl, sg, (PAGES_PER_BLOCK >> order), k) {
			clean_dcache(addr, addr + (PAGE_SIZE << order));
			addr = (unsigned long)addr + (PAGE_SIZE << order);
		}
		kt = ktime_sub(ktime_get(), kt);
		preempt_enable();
		time_used = ktime_to_us(kt);

		time_used_total += time_used;
		time_elapsed[loop_cnt] = time_used;
		loop_cnt++;

		if (time_used > max_time_used)
			max_time_used = time_used;

		if (time_used < min_time_used)
			min_time_used = time_used;
	}

	if (loop_cnt == TOTAL_TEST_LOOP)
		copied = output_result(buf, copied, time_used_total, TOTAL_TEST_LOOP, min_time_used, max_time_used);
	else
		goto loop_again;

	return copied;
}

enum dcache_op_t {
	DCACHE_CLEAN,
	DCACHE_INVAL,
};

static int get_dcache_test_by_order(char *buf, int offset, enum dcache_op_t type)
{
	int retval = offset;
	int order, idx, i, j, subpage_idx;
	struct scatterlist *sg;
	struct page **pages = NULL, **sub_pages = NULL, *page;

	/* Allocate memory for sgtable */
	if (sg_alloc_table(&table, PAGES_PER_BLOCK, GFP_KERNEL)) {
		pr_info("%s alloc sgtable fail\n", __func__);
		retval += snprintf(buf + retval, PAGE_SIZE - retval, "alloc sgtable fail\n");
		goto exit;
	}

	sg = table.sgl;
	for (idx = 0; idx < ARRAY_SIZE(orders); idx++) {

		order = orders[idx];
		pages = vmalloc(sizeof(struct page *) * (PAGES_PER_TEST >> order));
		sub_pages = vmalloc(sizeof(struct page *) * PAGES_PER_TEST);

		/* Error handling for NULL pages */
		if (pages == NULL || sub_pages == NULL) {
			retval += snprintf(buf + retval, PAGE_SIZE - retval, "alloc page array fail\n");
			goto free_page_array;
		}

		subpage_idx = 0;
		for (i = 0; i < (PAGES_PER_TEST >> order); i++) {
			pages[i] = alloc_pages(GFP_KERNEL, order);
			if (!pages[i]) {
				pr_info("%s alloc page fail\n", __func__);
				retval += snprintf(buf + retval, PAGE_SIZE - retval, "alloc page fail\n");

				/* Release allocated pages */
				for (j = 0; j < i; j++)
					__free_pages(pages[j], order);

				goto free_page_array;
			}

			page = pages[i];
			for (j = 0; j < (1 << order); j++) {
				sub_pages[subpage_idx] = page;
				page++;
				subpage_idx++;
			}
		}

		/* map test memory */
		test_mem = vmap(sub_pages, PAGES_PER_TEST, VM_MAP, PAGE_KERNEL);
		if (test_mem == NULL) {
			retval += snprintf(buf + retval, PAGE_SIZE - retval, "map test_mem fail\n");
			goto free_pages;
		}

		/* dcache clean by sg */
		if (!test_mem_check(true, TEST_MAGIC)) {
			pr_info("%s test_mem fail\n", __func__);
			retval += snprintf(buf + retval, PAGE_SIZE - retval, "test_mem fail\n");
			goto unmap_test_mem;
		}

		/* dcache clean or invalidate by sg */
		if (type == DCACHE_CLEAN)
			retval = dcache_clean_test_by_sg(buf, retval, order);
		else if (type == DCACHE_INVAL)
			retval = dcache_inval_test_by_sg(buf, retval, order);
		else
			retval += snprintf(buf + retval, PAGE_SIZE - retval, "No valid test type\n");

unmap_test_mem:
		vunmap(test_mem);

free_pages:
		for (i = 0; i < (PAGES_PER_TEST >> order); i++) {
			__free_pages(pages[i], order);
		}

free_page_array:
		if (sub_pages != NULL)
			vfree(sub_pages);
		if (pages != NULL)
			vfree(pages);
	}

	sg_free_table(&table);
exit:
	return retval;
}

static int get_dcache_clean_test(char *buf, const struct kernel_param *kp)
{
	int retval = 0;

	retval += snprintf(buf + retval, PAGE_SIZE - retval, "%6s %8s %5s %5s %8s %5s %8s\n",
			"order", "average", "min", "max", "total", "loop", "stddev");

	return get_dcache_test_by_order(buf, retval, DCACHE_CLEAN);
}

static const struct kernel_param_ops dcache_clean_test_param_ops = {
	.get = &get_dcache_clean_test,
};
module_param_cb(test_dcache_clean, &dcache_clean_test_param_ops, NULL, 0400);

static int get_dcache_inval_test(char *buf, const struct kernel_param *kp)
{
	int retval = 0;

	retval += snprintf(buf + retval, PAGE_SIZE - retval, "%6s %8s %5s %5s %8s %5s %8s\n",
			"order", "average", "min", "max", "total", "loop", "stddev");

	return get_dcache_test_by_order(buf, retval, DCACHE_INVAL);
}

static const struct kernel_param_ops dcache_inval_test_param_ops = {
	.get = &get_dcache_inval_test,
};
module_param_cb(test_dcache_invalidate, &dcache_inval_test_param_ops, NULL, 0400);

static int dcache_stress_by_sg(char *buf, int offset)
{
	int copied = offset;
	struct page **pages = NULL, *page;
	unsigned long addr;
	struct scatterlist *sgl, *sg;
	int tmp;
	unsigned int i, j, loop_cnt;
	ktime_t kt;
	u64 time_used, time_used_total;
	u64 min_time_used = U64_MAX, max_time_used = 0;

	/* Allocate memory for sgtable */
	if (sg_alloc_table(&table, PAGES_PER_BLOCK, GFP_KERNEL)) {
		copied += snprintf(buf + copied, PAGE_SIZE - copied, "alloc sgtable fail\n");
		goto exit;
	}

	pages = vmalloc(sizeof(struct page *) * PAGES_PER_BLOCK);

	/* Error handling for NULL pages */
	if (pages == NULL) {
		copied += snprintf(buf + copied, PAGE_SIZE - copied, "alloc page array fail\n");
		goto exit_freesg;
	}

	time_used_total = 0;
	sgl = table.sgl;

	for (loop_cnt = 0; loop_cnt < TOTAL_TEST_LOOP; loop_cnt++) {

		for (i = 0; i < PAGES_PER_BLOCK; i++) {
			pages[i] = alloc_pages(GFP_KERNEL | __GFP_ZERO, 0);
			if (!pages[i]) {
				copied += snprintf(buf + copied, PAGE_SIZE - copied, "alloc page fail\n");

				/* Release allocated pages */
				for (j = 0; j < i; j++)
					__free_pages(pages[j], 0);

				goto exit_vfree;
			}
		}

		sg = sgl;
		for (i = 0; i < PAGES_PER_BLOCK; i++) {
			page = pages[i];
			sg_set_page(sg, page, PAGE_SIZE, 0);
			sg = sg_next(sg);
		}

		kt = ktime_get();
		for_each_sg(sgl, sg, PAGES_PER_BLOCK, tmp) {
			page = sg_page(sg);
			addr = (unsigned long)page_to_virt(page);
			clean_dcache(addr, addr + PAGE_SIZE);
		}
		for_each_sg(sgl, sg, PAGES_PER_BLOCK, tmp) {
			page = sg_page(sg);
			addr = (unsigned long)page_to_virt(page);
			invalidate_dcache(addr, addr + PAGE_SIZE);
		}
		kt = ktime_sub(ktime_get(), kt);
		time_used = ktime_to_us(kt);
		time_used_total += time_used;
		time_elapsed[loop_cnt] = time_used;

		if (time_used > max_time_used)
			max_time_used = time_used;

		if (time_used < min_time_used)
			min_time_used = time_used;

		/* Release allocated pages */
		for (i = 0; i < PAGES_PER_BLOCK; i++)
			__free_pages(pages[i], 0);

	}

	copied += snprintf(buf + copied, PAGE_SIZE - copied, " %8s %5s %5s %8s %5s %8s\n",
			"average", "min", "max", "total", "loop", "stddev");

	copied = output_result(buf, copied, time_used_total, loop_cnt, min_time_used, max_time_used);

exit_vfree:
	vfree(pages);

exit_freesg:
	sg_free_table(&table);

exit:
	return copied;
}

static int get_dcache_stress(char *buf, const struct kernel_param *kp)
{
	int retval = 0;

	/* Stress dcache clean or invalidate by sg */
	retval = dcache_stress_by_sg(buf, retval);

	return retval;
}

static const struct kernel_param_ops dcache_stress_param_ops = {
	.get = &get_dcache_stress,
};
module_param_cb(test_dcache_stress, &dcache_stress_param_ops, NULL, 0400);

static int __init init_pgprof(void)
{
	return 0;
}
module_init(init_pgprof);

static void  __exit exit_pgprof(void)
{
}
module_exit(exit_pgprof);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("MediaTek Inc.");
MODULE_DESCRIPTION("MediaTek PGPROF");
