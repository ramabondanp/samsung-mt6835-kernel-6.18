// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <asm/kvm_host.h>
#include <asm/kvm_pkvm_module.h>
#include "malloc.h"
#include <asm/page-def.h>
#include "stdlib.h"
#include <nvhe/memory.h>
#include <nvhe/spinlock.h>
#include <mod_debug.h>

#define CALL_FROM_OPS(fn, ...) module_ops->fn(__VA_ARGS__)

//#define LOCAL_MALLOC_UT

// TODO: supposed that MKP_HEAP_START is depends on mkp reserved memory location
#define MKP_HEAP_START          0x80000000
#define CFG_MKP_CHUNK_SIZE	0x200000
#define MALLOC_ALIGN		8
#define MIN_ALLOC_SIZE		MALLOC_ALIGN

/* Use LSB of size field to indicate free (1) or allocated (0) */
#define FREE_BIT		1
#define SIZE_MASK		(~(size_t)FREE_BIT)
#define SET_FREE(sz)		((sz) | FREE_BIT)
#define SET_ALLOCATED(sz)	((sz) & SIZE_MASK)
#define IS_FREE(sz)		((sz) & FREE_BIT)
#define GET_SIZE(sz)		((sz) & SIZE_MASK)

#ifdef memset
#undef memset
#endif

struct BlockHeader {
	size_t size;			// block size (not including header/footer)
	struct BlockHeader *next;	// free list
};

struct BlockFooter {
	size_t size;			// same as the size in BlockHeader
};

#define MALLOC_METADATA_SZ	(sizeof(struct BlockHeader) + sizeof(struct BlockFooter))

static struct pkvm_module_ops *module_ops;
static int is_malloc_initialized;
static u64 heap_phys_start;
static u64 heap_phys_end;
static void *heap_hyp_start;
static void *heap_hyp_end;
static u64 heap_size;
struct BlockHeader *free_list;

static DEFINE_HYP_SPINLOCK(heap_lock);

static int sbrk(size_t nr_bytes)
{
	u64 nr_pages, start_pfn;
	int ret = 0;
	void *hyp_ptr = 0;

	if (!nr_bytes) {
		MOD_PUTS_V2("[MKP] sbrk failed - invalid nr_bytes.");
		return -1;
	}

	// donate pages
	nr_pages = nr_bytes >> PAGE_SHIFT;
	start_pfn = heap_phys_end >> PAGE_SHIFT;
	ret = module_ops->host_donate_hyp(start_pfn, nr_pages);
	if (ret) {
		MOD_PUTS_V2("[MKP] sbrk failed - host_donate_hyp failed:", ret);
		return -1;
	}

	heap_phys_start = heap_phys_end;
	heap_phys_end = heap_phys_start + nr_bytes;
	if (heap_phys_end <= heap_phys_start) {
		MOD_PUTS_V2("[MKP] sbrk failed - invalid heap range.");
		return -1;
	}
	heap_size += nr_bytes;
	hyp_ptr = (void *)(hyp_phys_to_virt((u64)heap_phys_start));
	module_ops->memset(hyp_ptr, 0, nr_bytes);
	heap_hyp_start = hyp_ptr;
	heap_hyp_end = (void *)((u64)heap_hyp_start + nr_bytes);

	return ret;
}

#ifdef LOCAL_MALLOC_UT
static void local_malloc_test(void);
#endif
int malloc_init(struct pkvm_module_ops *ops, u64 heap_start, u64 heap_size)
{
	int ret = 0;
	struct BlockFooter *footer;

	if (ops == NULL || (heap_start + heap_size) < heap_start ||
		heap_size < CFG_MKP_CHUNK_SIZE)
		goto failed;

	/* Initialize global variable */
	module_ops = ops;
	heap_phys_start = heap_start;
	heap_phys_end = heap_start;
	ret = sbrk((size_t)CFG_MKP_CHUNK_SIZE);
	if (ret) {
		ret = -1;
		goto failed;
	}

	/* Initialize heap structure */
	free_list = (struct BlockHeader *)heap_hyp_start;
	free_list->size = SET_FREE(heap_size - MALLOC_METADATA_SZ);
	free_list->next = NULL;
	footer = (struct BlockFooter *)
		((char *)heap_hyp_start + sizeof(struct BlockHeader) + GET_SIZE(free_list->size));
	footer->size = free_list->size;

	/* Ok, it's initialized */
	is_malloc_initialized = 1;

#if 0	/* TEST */
	{
		ret = module_ops->host_stage2_mod_prot((heap_phys_start + 0x100000) >> PAGE_SHIFT, 0, 1, false);
		if (ret)
			MOD_PUTS_V2("[MKP] malloc_init test fails.", ret);

		ret = module_ops->host_stage2_mod_prot((heap_phys_start + 0x100000) >> PAGE_SHIFT, KVM_PGTABLE_PROT_RWX, 1, false);
		if (ret)
			MOD_PUTS_V2("[MKP] malloc_init test remap fails.", ret);
	}
#endif

#ifdef LOCAL_MALLOC_UT
	/* Unit test */
	local_malloc_test();
#endif

failed:
	return ret;
}

void *malloc(size_t nr_bytes)
{
	struct BlockHeader *prev = NULL, *curr = NULL, *new_block = NULL;
	struct BlockFooter *new_footer = NULL, *curr_footer = NULL;
	void *target_ptr = NULL;
	size_t req_size = 0;
	size_t curr_size = 0;

	if (!is_malloc_initialized)
		return (void *)NULL;

	if (!nr_bytes)
		return (void *)NULL;

	req_size = ROUNDUP(nr_bytes, MALLOC_ALIGN);

	/* Iterating free_blocks */
	hyp_spin_lock(&heap_lock);

	curr = free_list;
	while (curr) {
		curr_size = GET_SIZE(curr->size);
		if (curr_size >= req_size) {
			/* Enough for splitting */
			if (curr_size >= req_size + MALLOC_METADATA_SZ + MIN_ALLOC_SIZE) {
				new_block = (struct BlockHeader *)((char *)curr + req_size + MALLOC_METADATA_SZ);
				new_block->size = SET_FREE(curr_size - req_size - MALLOC_METADATA_SZ);
				new_block->next = curr->next;

				/* Setup new footer */
				new_footer = (struct BlockFooter *)
					((char *)new_block + sizeof(struct BlockHeader) + GET_SIZE(new_block->size));
				new_footer->size = new_block->size;

				/* Mark curr as ALLOCATED and setup curr footer */
				curr->size = SET_ALLOCATED(req_size);
				curr_footer = (struct BlockFooter *)
					((char *)curr + sizeof(struct BlockHeader) + req_size);
				curr_footer->size = curr->size;

				/* Update free_list */
				if (prev)
					prev->next = new_block;
				else
					free_list = new_block;
			} else {
				/* No splitting */
				if (prev)
					prev->next = curr->next;
				else
					free_list = curr->next;

				/* Mark curr as ALLOCATED and setup curr footer */
				curr->size = SET_ALLOCATED(curr_size);
				curr_footer = (struct BlockFooter *)
					((char *)curr + sizeof(struct BlockHeader) + curr_size);
				curr_footer->size = curr->size;
			}

			/* Found */
			target_ptr = (char *)curr + sizeof(struct BlockHeader);
			break;
		}

		/* Find next free block */
		prev = curr;
		curr = curr->next;
	}

	hyp_spin_unlock(&heap_lock);

	return (void *)target_ptr;
}

void free(void *hyp_ptr)
{
	struct BlockHeader *block = NULL, *next = NULL;
	struct BlockHeader *curr = NULL, *prev = NULL, *prev_block = NULL;
	struct BlockFooter *footer = NULL, *prev_footer = NULL;
	size_t block_size = 0;
	size_t prev_size = 0;

	if (hyp_ptr == NULL)
		return;

	block = (struct BlockHeader *)((char *)hyp_ptr - sizeof(struct BlockHeader));
	block_size = GET_SIZE(block->size);

	hyp_spin_lock(&heap_lock);

	/* Try to merge with the next free block */
	next = (struct BlockHeader *)((char *)block + block_size + MALLOC_METADATA_SZ);
	if ((char *)next < (char *)heap_hyp_end && IS_FREE(next->size)) {
		/* Next block is free, merge with it */
		size_t next_size = GET_SIZE(next->size);

		block_size += next_size + MALLOC_METADATA_SZ;

		/* Remove next from free list */
		curr = free_list;
		prev = NULL;
		while (curr) {
			if (curr == next) {
				if (prev)
					prev->next = curr->next;
				else
					free_list = curr->next;
				break;
			}
			prev = curr;
			curr = curr->next;
		}
	}

	/* Try to merge with the prev free block */
	if ((char *)block > (char *)heap_hyp_start) {
		prev_footer = (struct BlockFooter *)((char *)block - sizeof(struct BlockFooter));
		prev_size = GET_SIZE(prev_footer->size);
		prev_block = (struct BlockHeader *)((char *)block - MALLOC_METADATA_SZ - prev_size);

		if (IS_FREE(prev_block->size)) {
			/* Previous block is free, merge with it */
			/* Merge prev_block and block */
			prev_block->size = SET_FREE(prev_size + MALLOC_METADATA_SZ + block_size);
			footer = (struct BlockFooter *)
				((char *)prev_block + sizeof(struct BlockHeader) + GET_SIZE(prev_block->size));
			footer->size = prev_block->size;

			/* Don't insert block to free list, just return */
			hyp_spin_unlock(&heap_lock);
			return;
		}
	}

	/* Insert to the frontmost position of the free list */
	block->size = SET_FREE(block_size);
	block->next = free_list;
	free_list = block;

	/* Setup footer */
	footer = (struct BlockFooter *)((char *)block + sizeof(struct BlockHeader) + block_size);
	footer->size = block->size;

	hyp_spin_unlock(&heap_lock);
}

#ifdef LOCAL_MALLOC_UT
#define MALLOC_TEST_BUFFERS	(10)
#define MALLOC_TEST_STRESS	(32768)
static void local_malloc_test(void)
{
	void *buffers[MALLOC_TEST_BUFFERS];
	void **stress;
	int i, j;
	size_t size;

	/* Allocate 1M */
	for (i = 0; i < 8; i++) {
		size = 0x20000;	/* 128K */
		buffers[i] = malloc(size);
		if (buffers[i] != NULL)
			MOD_PUTS_V2("local_malloc_test - alloc", buffers[i], size);
	}

	/* Allocate 768K */
	i = 8;
	size = 0xC0000;	/* 768K */
	buffers[i] = malloc(size);
	if (buffers[i] != NULL)
		MOD_PUTS_V2("local_malloc_test - alloc", buffers[i], size);

	/* Allocate 512K (expected fail) */
	i = 9;
	size = 0x80000;	/* 512K */
	buffers[i] = malloc(size);
	if (buffers[i] != NULL)
		MOD_PUTS_V2("(TEST IS FAIL) local_malloc_test - alloc", buffers[i], size);
	else
		MOD_PUTS_V2("local_malloc_test - alloc failed", buffers[i], size);

	/* Free buffers[7], buffers[6], buffers[4], buffers[5] */
	free(buffers[7]);
	buffers[7] = NULL;
	free(buffers[6]);
	buffers[6] = NULL;
	free(buffers[4]);
	buffers[4] = NULL;
	free(buffers[5]);
	buffers[5] = NULL;

	/* Allocate 512K (expected success) */
	i = 9;
	size = 0x80000;	/* 512K */
	buffers[i] = malloc(size);
	if (buffers[i] != NULL)
		MOD_PUTS_V2("local_malloc_test - alloc", buffers[i], size);	// same as buffers[4]
	else
		MOD_PUTS_V2("(TEST IS FAIL) local_malloc_test - alloc failed", buffers[i], size);

	/* Free buffers[0], buffers[1], buffers[3], buffers[2] */
	free(buffers[0]);
	buffers[0] = NULL;
	free(buffers[1]);
	buffers[1] = NULL;
	free(buffers[3]);
	buffers[3] = NULL;
	free(buffers[2]);
	buffers[2] = NULL;

	/* Allocate 512K (expected success) */
	i = 0;
	size = 0x80000;	/* 512K */
	buffers[i] = malloc(size);
	if (buffers[i] != NULL)
		MOD_PUTS_V2("local_malloc_test - alloc", buffers[i], size);	// same as buffers[0]
	else
		MOD_PUTS_V2("(TEST IS FAIL) local_malloc_test - alloc failed", buffers[i], size);

	/* Free buffers[9], buffers[8], buffers[0] */
	free(buffers[9]);
	buffers[9] = NULL;
	free(buffers[8]);
	buffers[8] = NULL;
	free(buffers[0]);
	buffers[0] = NULL;

	/* Stress */
	size = sizeof(void *) * MALLOC_TEST_STRESS;
	stress = (void **)malloc(size);
	if (stress != NULL)
		MOD_PUTS_V2("local_malloc_test - alloc", stress, size);	// same as buffers[0]
	else
		MOD_PUTS_V2("(TEST IS FAIL) local_malloc_test - alloc failed", stress, size);

	for (i = 0; i < MALLOC_TEST_STRESS; i++) {
		stress[i] = malloc(MIN_ALLOC_SIZE);
		if (stress[i] == NULL)
			break;
	}

	if (i != MALLOC_TEST_STRESS)
		MOD_PUTS_V2("local_malloc_test - alloc failed at", i);
	else
		i = MALLOC_TEST_STRESS - 1;

	j = i;
	/* Stress - free partial */
	for (; i >= 0; i--) {
		if (i % 3 == 1)
			free(stress[i]);
	}

	/* Stress - free partial */
	for (i = j; i >= 0; i--) {
		if (i % 3 == 2)
			free(stress[i]);
	}

	/* Stress - free partial */
	for (i = j; i >= 0; i--) {
		if (i % 3 == 0)
			free(stress[i]);
	}

	free(stress);

	/* Allocate 512K (expected success) */
	i = 0;
	size = 0x80000;	/* 512K */
	buffers[i] = malloc(size);
	if (buffers[i] != NULL)
		MOD_PUTS_V2("local_malloc_test - alloc", buffers[i], size);	// same as buffers[0]
	else
		MOD_PUTS_V2("(TEST IS FAIL) local_malloc_test - alloc failed", buffers[i], size);

	if (buffers[i] != ((char *)heap_hyp_start + sizeof(struct BlockHeader)))
		MOD_PUTS_V2("(TEST IS FAIL) local_malloc_test - alloc", buffers[i], size, heap_hyp_start);
	else
		MOD_PUTS_V2("(TEST IS PASS)");

	free(buffers[i]);
}
#endif
