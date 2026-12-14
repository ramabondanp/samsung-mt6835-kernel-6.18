// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */
#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>
#include <nvhe/spinlock.h>
#include "lib/malloc.h"
#include "handle.h"
#include "policy.h"
#include "mkp_err.h"
#include "pkvm_mkp_printk.h"

#ifdef memset
#undef memset
#endif

/* The predicates checked here are taken from lib/list_debug.c. */
/*
bool __list_add_valid(struct list_head *new, struct list_head *prev,
		      struct list_head *next)
{
	if (NVHE_CHECK_DATA_CORRUPTION(next->prev != prev) ||
	    NVHE_CHECK_DATA_CORRUPTION(prev->next != next) ||
	    NVHE_CHECK_DATA_CORRUPTION(new == prev || new == next))
		return false;

	return true;
}
*/
/*
bool __list_del_entry_valid(struct list_head *entry)
{
	struct list_head *prev, *next;

	prev = entry->prev;
	next = entry->next;

	if (NVHE_CHECK_DATA_CORRUPTION(next == LIST_POISON1) ||
	    NVHE_CHECK_DATA_CORRUPTION(prev == LIST_POISON2) ||
	    NVHE_CHECK_DATA_CORRUPTION(prev->next != entry) ||
	    NVHE_CHECK_DATA_CORRUPTION(next->prev != entry))
		return false;

	return true;
}
*/
/* Global list for handles */
static hyp_spinlock_t handle_glist_lock __cacheline_aligned;
static struct list_head handle_glist;

/* Maintainable IPA range */
u64 HANDLE_IPA_START = 0x40000000;
u64 HANDLE_IPA_END;

/* Pool for handle */
static hyp_spinlock_t handle_lock __cacheline_aligned;
static u32 handle_start;
static u32 handle_exhausted;
static u32 handle_key;

/* For mapping compaction */
hyp_spinlock_t cb_lock __cacheline_aligned;
union compact_blk_2MB *cb_section;
u64 cbs_cnt;

/* Synchronize exception handling */
#ifdef MERGE_S2EL1_IN_LEGACY
rwlock_t trap_lock __cacheline_aligned;
int trap_entry[SMP_MAX_CPUS];
#endif
// bool support_s2_mapping_compaction = false;

/* For granting tickets */
static int grant_ticket[SMP_MAX_CPUS];
static bool start_granting = false;
int exception_handling_kicked[SMP_MAX_CPUS];	// To notify us that exception handling is started. This is a trick for grant ticket on pKVM MKP.
static u64 ticket_key;
static bool forbid_root_handle;

/* Hash table for handles */
#define HASH_TABLE_SIZE		(16)
#define HASH_BUCKET_ENTRY(x)	(x % HASH_TABLE_SIZE)
static hash_bucket_t handle_htab[HASH_TABLE_SIZE];

static unsigned char scramble_byte(unsigned char pk, unsigned char ci, unsigned char i)
{
	unsigned char xi = 0, yi = 0, zi = 0;

	xi = ci ^ pk;
	yi = (unsigned char)(254 - (254 & i)) | (unsigned char)(127 ^ i);
	zi = xi ^ yi;

	return zi;
}

u32 scramble_handle(u32 handle)
{
	static const u32 byte_mask = 0x000000ff;
	unsigned char i, k;
	unsigned char ci, pk, zi;
	u32 c_mask = 0, p_mask = 0, res = 0;

	for (i = 0, k = i + 1; i < sizeof(u32); i++, k++) {
		k = k % sizeof(u32);
		c_mask = byte_mask << (i * 8);
		p_mask = byte_mask << (k * 8);
		pk = (handle_key & p_mask) >> (k * 8);
		ci = (handle & c_mask) >> (i * 8);
		zi = scramble_byte(pk, ci, i);
		res = res | (zi << (i * 8));
	}

	return res;
}

/* Try to get policy info from IPA */
u32 query_policy_from_ipa(u64 ipa)
{
	struct handle_object *tmp;
	struct list_head *itr;
	u64 tend;
	u32 policy = MKP_POLICY_NR;

	hyp_spin_lock(&handle_glist_lock);

	list_for_each(itr, &handle_glist) {
		tmp = list_entry(itr, struct handle_object, list);
		if (ipa < tmp->start)
			continue;

		/* Is ipa in the range */
		tend = tmp->start + tmp->size;
		if (ipa < tend) {
			policy = tmp->policy;
			break;
		}
	}

	hyp_spin_unlock(&handle_glist_lock);

	return policy;
}

/*
 * (NOTE)
 * There will be some frequent accesses on some handles.
 * Implement the chaining of hash table entries as LRU will
 * make this situation work better.
 */

/* Place handle obj in LRU order */
static inline void __add_to_handle_htab(struct handle_object *obj)
{
	u32 bucket = HASH_BUCKET_ENTRY(obj->handle);
	hyp_spinlock_t *lock = &handle_htab[bucket].hLock;

	hyp_spin_lock(lock);
	obj->hList = handle_htab[bucket].hList;
	handle_htab[bucket].hList = obj;
	hyp_spin_unlock(lock);
}

static void destroy_handle_object(struct handle_object *obj)
{
	/* Sanity check */
	if (obj == NULL)
		return;

	free(obj);
}

/*
 * Place handle obj.
 *
 * Expect being called by create/destroy_handle directly.
 */
static void add_to_handle_htab(struct handle_object *obj)
{
	__add_to_handle_htab(obj);
}

/* Remove handle obj */
static inline struct handle_object *__del_from_handle_htab(u32 handle)
{
	u32 bucket = HASH_BUCKET_ENTRY(handle);
	struct  handle_object **pprev = &handle_htab[bucket].hList;
	hyp_spinlock_t *lock = &handle_htab[bucket].hLock;
	struct handle_object *obj = NULL;

	hyp_spin_lock(lock);
	while (*pprev != NULL) {
		if ((*pprev)->handle == handle) {
			obj = *pprev;
			*pprev = obj->hList;
			obj->hList = NULL;
			break;
		}
		pprev = &(*pprev)->hList;
	}
	hyp_spin_unlock(lock);

	return obj;
}

/*
 * Remove handle obj.
 *
 * Expect being called by destroy_handle directly.
 */
static struct handle_object *del_from_handle_htab(u32 handle)
{
	u32 real_handle;

	real_handle = scramble_handle(handle);
	return __del_from_handle_htab(real_handle);
}

/*
 * Put back handle obj.
 *
 * Expect being called by operations except for create/destroy_handle
 */
void put_back_handle(struct handle_object *obj)
{
	/* Sanity check */
	if (obj == NULL)
		return;

	__add_to_handle_htab(obj);
}

/*
 * Take out handle obj
 *
 * Expect being called by operations except for destroy_handle.
 */
struct handle_object *take_out_handle(u32 handle)
{
	u32 real_handle;

	real_handle = scramble_handle(handle);

	return __del_from_handle_htab(real_handle);
}

/* Validation on policy, characteristics */
int validate_handle(struct handle_object *obj, enum mkp_policy_id policy, u32 check_char, bool destroy)
{
	/* Validate policy */
	if (obj->policy != policy) {
		BUG_ON(1);
		return ERR_INVALID_POLICY;
	}

	/* Validate characteristic */
	if (get_policy_characteristic(policy) & check_char) {
		do_policy_action(policy, __func__, __LINE__);
		return ERR_INVALID_CHAR;
	}

	/* Validate attr if this is a validation for destroy */
	if (destroy && (obj->attrset & ATTR_DESTROY_FORBIDDEN))
		return ERR_INVALID_ATTR;

	return 0;
}

static u32 local_get_trng(void)
{
	struct arm_smccc_res res;
	u64 curr_time = module_ops->get_time();
	u32 trng_val = (u32)(curr_time >> 32) ^ curr_time;

	arm_smccc_1_1_smc(ARM_SMCCC_TRNG_RND64, /* dummy argument */0, &res);
	trng_val ^= (u32)res.a1;

	return trng_val;
}

int init_handle_manipulation(u64 start_ipa, u64 dram_size)
{
	int i;
	hash_bucket_t *bucket;
	hyp_spinlock_t *lock;
	u64 platform_dram_size = dram_size;	// TODO: read DRAM size from pkvm
	size_t cbs_size;

	/* handle glist */
	INIT_LIST_HEAD(&handle_glist);

	/* Initialize global lock explicitly */
	hyp_spin_lock_init(&handle_glist_lock);

	/* Initialize bucket lock explicitly */
	for (i = 0; i < HASH_TABLE_SIZE; i++) {
		bucket = &handle_htab[i];
		lock = &bucket->hLock;
		hyp_spin_lock_init(lock);
	}

	/* Get maintainable IPA range */
	HANDLE_IPA_START = start_ipa;
	HANDLE_IPA_END = HANDLE_IPA_START + platform_dram_size;
	if (HANDLE_IPA_END < HANDLE_IPA_START)
		return -1;

	/* Initialize handle pool */
	hyp_spin_lock_init(&handle_lock);
	handle_start = local_get_trng();
	handle_exhausted = handle_start - 1;
	handle_key = local_get_trng();

	/* Initialize structure for mapping compaction */
	hyp_spin_lock_init(&cb_lock);
	cbs_cnt = (platform_dram_size + MAPPING_2M - 1) / MAPPING_2M;
	cbs_size = cbs_cnt * sizeof(union compact_blk_2MB);
	cb_section = (union compact_blk_2MB *)malloc(cbs_size);
	if (cb_section)
		module_ops->memset((void *)cb_section, 0, cbs_size);
	else
		MOD_PUTS_V2("init_handle_manipulation - failed to allocate cb_section.");

	/* Initialize structures for synchronization of exception handling and granting tickets */
#ifdef MERGE_S2EL1_IN_LEGACY
	rw_lock_init(&trap_lock);
#endif
	for (i = 0; i < SMP_MAX_CPUS; i++) {
#ifdef MERGE_S2EL1_IN_LEGACY
		trap_retry[i] = 0;
#endif
		grant_ticket[i] = 0;
	}

	/* TODO: Generate key for ticket */
	ticket_key = ((u64)local_get_trng() << 32) | (u64)local_get_trng();

	/* TODO: Check whether we support s2 mapping compaction */
	// support_s2_mapping_compaction = mkp_support_s2_mapping_compaction();
	return 0;
}

static void del_from_handle_glist(struct handle_object *obj)
{
	hyp_spin_lock(&handle_glist_lock);
	list_del(&obj->list);
	hyp_spin_unlock(&handle_glist_lock);
}

static struct handle_object *create_handle_object(void)
{
	return malloc(sizeof(struct handle_object));
}

/*
 * Do validation on IPA ranges and add the obj to the
 * sorted global list if validation is pass.
 */
static int validate_add_to_handle_glist(struct handle_object *obj)
{
	struct handle_object *tmp;
	struct list_head *itr;
	u64 tend, end = obj->start + obj->size;
	int ret = 0;

	hyp_spin_lock(&handle_glist_lock);

	/* Add the obj to the list in ascending order */
	list_for_each(itr, &handle_glist) {

		tmp = list_entry(itr, struct handle_object, list);
		if (obj->start < tmp->start) {
			/* tail overlapped */
			if (end > tmp->start)
				ret = -1;
			break;
		}

		tend = tmp->start + tmp->size;
		/* head overlapped */
		if (obj->start < tend) {
			ret = -1;
			break;
		}
	}

	/* No overlap */
	if (ret == 0)
		list_add_tail(&obj->list, itr);

	hyp_spin_unlock(&handle_glist_lock);

	return ret;
}

/*
 * Create handle for further operations - for HVC_FUNC_CREATE_HANDLE
 *
 * Caller should guarantee policy is valid.
 * Return a positive integer if success or return 0 if fail.
 */
u32 create_handle(u64 ipa, u64 size, enum mkp_policy_id policy)
{
	u64 range_end;
	struct handle_object *handle_obj = NULL;
	u32 ret_handle, scrambled_handle;

	/* Sanity check (TBD) */
	if (ipa == 0 || (ipa % PAGE_SIZE) != 0) {
		MOD_PUTS_V2("[MKP] create_handle failed - invalid ipa:", (u64)ipa);
		return 0;
	}

	if (size == 0 || (size % PAGE_SIZE) != 0) {
		MOD_PUTS_V2("[MKP] create_handle failed - invalid size:", (u64)size);
		return 0;
	}

	/* TBD: the size should not exceed 1GB */

	/* IPA range should be maintainable */
	range_end = ipa + size;
	if (ipa > range_end || ipa < HANDLE_IPA_START || range_end > HANDLE_IPA_END) {
		MOD_PUTS_V2("[MKP] create_handle failed - invalid range:", (u64)ipa, (u64)range_end);
		return 0;
	}

	/* The handle creation for MKP_POLICY_MKP is forbidden? */
	if (forbid_root_handle && policy == MKP_POLICY_MKP) {
		MOD_PUTS_V2("[MKP] create_handle failed - root handle forbidden");
		BUG_ON(1);
		return 0;
	}

	/* Create handle object */
	handle_obj = create_handle_object();
	if (handle_obj == NULL) {
		MOD_PUTS_V2("[MKP] create_handle failed - failed to create handle_object.");
		return 0;
	}

	/*
	 * ->policy may be referenced right after the insertion of this handle_obj.
	 * So let's move its initialization here.
	 */
	handle_obj->policy = policy;

	/*
	 * Check whether input IPA range overlaps others
	 * [start, end) = [ipa, ipa + size)
	 */
	handle_obj->start = ipa;
	handle_obj->size = size;
	if (validate_add_to_handle_glist(handle_obj) < 0) {
		MOD_PUTS_V2("[MKP] create_handle failed - validation failed:", (u64)ipa, (u64)size);
		free(handle_obj);
		BUG_ON(1);
		return 0;
	}

retry:
	/* Generate handle */
	hyp_spin_lock(&handle_lock);

	/*
	 * If handle number is exhausted...
	 * The last one will be left as unused and unavailable...
	 * It's fine.
	 */
	if (handle_start == handle_exhausted) {
		hyp_spin_unlock(&handle_lock);
		del_from_handle_glist(handle_obj);
		free(handle_obj);
		MOD_PUTS_V2("[MKP] create_handle failed - no available handles.");
		return 0;
	}

	/* Get current handle value and update for the next one */
	ret_handle = handle_start++;
	hyp_spin_unlock(&handle_lock);

	/* Scramble handle , TODO: */
	scrambled_handle = scramble_handle(ret_handle);

	/* We don't expect the handle returned is 0, TODO: */
	if (scrambled_handle == 0)
		goto retry;

	/* Setup handle object */
	handle_obj->handle = ret_handle;
	handle_obj->attrset = ATTR_SET_DEFAULT;

#if 0	/* Unnecessary in pKVM */
	/* Set maps */
	handle_obj->maps.cbi = (ipa - HANDLE_IPA_START) / MAPPING_2M;
	handle_obj->maps.cbn = (range_end - 1 - HANDLE_IPA_START) / MAPPING_2M - handle_obj->maps.cbi + 1;
	handle_obj->maps.ro = 0;
	handle_obj->maps.rw = 0;
	handle_obj->maps.nx = 0;
	handle_obj->maps._x = 0;
	handle_obj->maps.um = 0;
#endif

	/* Add to hash table */
	add_to_handle_htab(handle_obj);

	return scrambled_handle;
}

/*
 * Destroy handle if validation is passed - for HVC_FUNC_DESTROY_HANDLE
 *
 * Caller should guarantee policy is valid.
 * Return 0 if success or return negative value if fail,
 */
int destroy_handle(u32 handle, enum mkp_policy_id policy)
{
	struct handle_object *handle_obj = NULL;
	int ret = 0;

	/* Take out the handle */
	handle_obj = del_from_handle_htab(handle);
	if (handle_obj == NULL)
		return ERR_INVALID_HANDLE;

	/* Do validation */
	ret = validate_handle(handle_obj, policy, HANDLE_PERMANENT, true);
	if (ret != 0) {
		MOD_PUTS_V2("[MKP] destroy_handle failed - validation failed.");
		goto exit;
	}

	/* Recover to original s2 mapping attrs for MT_MEM */
	if (handle_obj->attrset != ATTR_SET_DEFAULT) {
		ret = reset_to_s2_mapping_attrs(handle_obj);
		if (ret != 0) {
			MOD_PUTS_V2("[MKP] destroy_handle failed - reset s2 mapping failed.");
			goto exit;
		}
	}

	/* After validation is passed, handle can be removed safely */
	del_from_handle_glist(handle_obj);
	destroy_handle_object(handle_obj);

exit:
	/* Put the handle back */
	if (ret != 0)
		add_to_handle_htab(handle_obj);

	return ret;
}

/*
 * The pairs of produce_ticket & consume_ticket should
 * be run in the atomic sequence (no change on cpuid).
 */

/* produce_ticket: 0 -> 1 */
bool produce_ticket(u32 cpuid, u64 number)
{
	/* Return true if granting is not started */
	if (!start_granting)
		return true;

	if (cpuid >= SMP_MAX_CPUS)
		return false;

	if (number != ticket_key)
		return false;

	if (grant_ticket[cpuid] == 1)
		return false;

	grant_ticket[cpuid] = 1;
	return true;
}

/* consume_ticket: 1 -> 0 */
bool consume_ticket(u32 cpuid)
{
	/* Return true if granting is not started */
	if (!start_granting)
		return true;

	/* No corresponding exception occur on this CPU. Postpone the ticket granting (pKVM MKP only) */
	if (exception_handling_kicked[cpuid] != 1)
		return true;

	if (cpuid >= SMP_MAX_CPUS)
		return false;

	if (grant_ticket[cpuid] == 0)
		return false;

	grant_ticket[cpuid] = 0;
	return true;
}

/*
 * Start granting - After granting starts,
 * handle creation for MKP_POLICY_MKP is forbidden.
 */
void mkp_kick_off_granting(u64 ticket_base)
{
	u64 *ptr;

	if (ticket_base == 0) {
		MOD_PUTS_V2("mkp_kick_off_granting: ticket_base is 0");
		do_action_panic(__func__, __LINE__);
		return;
	}

	/* Setup temp VA in pKVM */
	ptr = (u64 *)module_ops->fixmap_map(ticket_base);

	/* Sanity check before new assignment */
	if (*ptr != (u64)0x6d6b7021) {
		MOD_PUTS_V2("mkp_kick_off_granting: invalid ticket");
		do_action_panic(__func__, __LINE__);

		/* Clear temp VA in pKVM */
		module_ops->fixmap_unmap();
		return;
	}

	/* Assign new key to ticket */
	*ptr = ticket_key;

	/* Clear temp VA in pKVM */
	module_ops->fixmap_unmap();

	/* Kick off */
	start_granting = true;

	/* No more handle creation for MKP_POLICY_MKP */
	forbid_root_handle = true;
}

/* #define LOG_DETAIL */

#if defined(ENABLE_UNIT_TEST)
/*--------------- Unit tests ---------------*/

static void dump_handle_htab(void)
{
	int i;
	hash_bucket_t *bucket;
	struct handle_object *obj;
	hyp_spinlock_t *lock;

	for (i = 0; i < HASH_TABLE_SIZE; i++) {
		bucket = &handle_htab[i];
		lock = &bucket->hLock;
		hyp_spin_lock(lock);
		obj = bucket->hList;
		MOD_PUTS_V2("Bucket:", i);
		while (obj != NULL) {
			MOD_PUTS_V2("------------", obj->handle, (u64)obj);
			obj = obj->hList;
		}
		hyp_spin_unlock(lock);
	}
}

static int test_handle_htab(int count)
{
#define HANDLE(x)	(uint32_t)(x+1)
#define INDEX(x)	(x-1)

	struct handle_object **handlep_array = malloc(sizeof(struct handle_object *) * count);
	struct handle_object *handle_obj;
	int i, err = 0;
	uint32_t handle;

	/* create handle objects */
	for (i = 0; i < count; i++) {
		handlep_array[i] = create_handle_object();
		handlep_array[i]->handle = HANDLE(i);
#ifdef LOG_DETAIL
		MOD_PUTS_V2("thh:", i, handlep_array[i]->handle);
#endif
		add_to_handle_htab(handlep_array[i]);
	}
	dump_handle_htab();

	/* lookup */
	for (i = 0; i < count * 3; i++) {
		handle = ((i + 1) * 0xfff) % (count + 1);
		handle_obj = take_out_handle(scramble_handle(handle));
#ifdef LOG_DETAIL
		MOD_PUTS_V2("thh lookup:", i, handle, (u64)handle_obj);
#endif
		if (handle > 0 && handle_obj != NULL && handle_obj != handlep_array[INDEX(handle)])
			err++;

		put_back_handle(handle_obj);
	}

	/* destroy 1st half */
	for (i = count/2; i >= 0; i--) {
		handle_obj = del_from_handle_htab(scramble_handle(HANDLE(i)));
#ifdef LOG_DETAIL
		MOD_PUTS_V2("(destroy)", i, HANDLE(i), (u64)handle_obj);
#endif
		if (handle_obj != handlep_array[i])
			err++;

		destroy_handle_object(handle_obj);
	}
	dump_handle_htab();

	/* lookup - 2 */
	for (i = 0; i < count * 3; i++) {
		handle = ((i + 2) * 0xffe) % (count + 1);
		handle_obj = take_out_handle(scramble_handle(handle));
#ifdef LOG_DETAIL
		MOD_PUTS_V2("thh lookup 2:", i, handle, (u64)handle_obj);
#endif
		if (handle > 0 && handle_obj != NULL &&  handle_obj != handlep_array[INDEX(handle)])
			err++;

		put_back_handle(handle_obj);
	}

	/* destroy remaining objects */
	for (i = 0; i < count; i++) {
		handle_obj = del_from_handle_htab(scramble_handle(HANDLE(i)));
		if (handle_obj == NULL) {
#ifdef LOG_DETAIL
			MOD_PUTS_V2("(..empty)", i, HANDLE(i), (u64)handle_obj);
#endif
		} else {
#ifdef LOG_DETAIL
			MOD_PUTS_V2("(destroy)", i, HANDLE(i), (u64)handle_obj);
#endif
			if (handle_obj != handlep_array[i])
				err++;
			destroy_handle_object(handle_obj);
		}
	}
	dump_handle_htab();
	free(handlep_array);
	return err;
#undef INDEX
#undef HANDLE
}

typedef struct ipa_range {
	uint64_t ipa;
	uint64_t size;
	bool valid;
	struct handle_object *obj;
} ipa_range_t;

#ifdef LOG_DETAIL
static void dump_handle_glist(void)
{
	struct handle_object *tmp;
	struct list_head *itr;

	hyp_spin_lock(&handle_glist_lock);

	list_for_each(itr, &handle_glist) {
		tmp = list_entry(itr, struct handle_object, list);
		MOD_PUTS_V2("----", tmp->start, tmp->size);
	}

	hyp_spin_unlock(&handle_glist_lock);
}
#endif

static int test_handle_glist(int count, uint32_t *ipa_ptr, uint32_t *size_ptr)
{
#define TEST_IPA_MAX		(0x10000)
#define TEST_IPA_MIN		(0x0)
#define TEST_IPA_RANGE_SIZE	(0x1000)

	ipa_range_t *input_ipa = malloc(sizeof(ipa_range_t) * count);
	ipa_range_t *sorted_ipa = malloc(sizeof(ipa_range_t) * count); /* sorted by ipa */
	int i, j, k, err = 0;
	uint64_t ipa, size, iend;
	struct handle_object *obj;

	for (i = 0; i < count; i++) {
		ipa = ipa_ptr[i] % TEST_IPA_MAX;
		size = size_ptr[i] % TEST_IPA_RANGE_SIZE;
		k = 0;
		for (j = 0; j < i; j++) {
			iend = input_ipa[j].ipa + input_ipa[j].size;
			/* No overlap with existing one */
			if (input_ipa[j].valid == false) {
				k++;
			} else {
				if (ipa >= iend || (ipa + size) <= input_ipa[j].ipa)
					k++;
			}
		}

		input_ipa[i].ipa = ipa;
		input_ipa[i].size = size;
		if (k == i)
			input_ipa[i].valid = true;
		else
			input_ipa[i].valid = false;

#ifdef LOG_DETAIL
		MOD_PUTS_V2("thg:", i, input_ipa[i].ipa, input_ipa[i].size);
		if (input_ipa[i].valid)
			MOD_PUTS_V2("true");
		else
			MOD_PUTS_V2("false");
#endif

		obj = create_handle_object();
		obj->start = ipa;
		obj->size = size;
		if (validate_add_to_handle_glist(obj) < 0) {
			free(obj);
			if (input_ipa[i].valid != false)
				err++;
			input_ipa[i].obj = NULL;
		} else {
			if (input_ipa[i].valid != true)
				err++;
			input_ipa[i].obj = obj;
		}
	}

#ifdef LOG_DETAIL
	MOD_PUTS_V2("thg line:", __LINE__, err);
	//rkp_printf("%d:%d\n", __LINE__, err);
	dump_handle_glist();
#endif

	sorted_ipa[0] = input_ipa[0];
	for (i = 1; i < count; i++) {
		k = i;
		for (j = 0; j < i; j++) {
			if (input_ipa[i].ipa < sorted_ipa[j].ipa) {
				k = j;
				break;
			}
		}
		for (j = i; j > k; j--) {
			sorted_ipa[j] = sorted_ipa[j-1];
		}
		sorted_ipa[k] = input_ipa[i];
	}

#ifdef LOG_DETAIL
	/* Sorted result */
	for (i = 0; i < count; i++) {
		MOD_PUTS_V2("thg sorted:", i, sorted_ipa[i].ipa, sorted_ipa[i].size);
		if (sorted_ipa[i].valid)
			MOD_PUTS_V2("true");
		else
			MOD_PUTS_V2("false");
	}
#endif

	/* Compare sorted result with glist - 1 */
	{
		struct handle_object *tmp;
		struct list_head *itr;

		i = 0;

		hyp_spin_lock(&handle_glist_lock);

		list_for_each(itr, &handle_glist) {
			tmp = list_entry(itr, struct handle_object, list);

			/* Find the valid element */
			while (sorted_ipa[i].valid == false)
				i++;

			/* start comparison */
			if (sorted_ipa[i].ipa != tmp->start || sorted_ipa[i].size != tmp->size)
				err++;

			i++;
		}

		hyp_spin_unlock(&handle_glist_lock);
	}

#ifdef LOG_DETAIL
	MOD_PUTS_V2("thg line:", __LINE__, err);
	//rkp_printf("%d:%d\n", __LINE__, err);
#endif

	/* Try to remove some entries */
	for (i = 0; i < count ; i++) {
		if (sorted_ipa[i].valid == true) {
			if (((i + 0xf) * 0xfb) % 2) {
				del_from_handle_glist(sorted_ipa[i].obj);
				destroy_handle_object(sorted_ipa[i].obj);
				sorted_ipa[i].valid = false;
				sorted_ipa[i].obj = NULL;
			}
		}
	}

#ifdef LOG_DETAIL
	dump_handle_glist();

	/* Sorted result */
	for (i = 0; i < count; i++) {
		MOD_PUTS_V2("thg sorted:", i, sorted_ipa[i].ipa, sorted_ipa[i].size);
		if (sorted_ipa[i].valid)
			MOD_PUTS_V2("true");
		else
			MOD_PUTS_V2("false");
	}
#endif

	/* Compare sorted result with glist - 2 */
	{
		struct handle_object *tmp;
		struct list_head *itr;

		i = 0;

		hyp_spin_lock(&handle_glist_lock);

		list_for_each(itr, &handle_glist) {
			tmp = list_entry(itr, struct handle_object, list);

			/* Find the valid element */
			while (sorted_ipa[i].valid == false)
				i++;

			/* start comparison */
			if (sorted_ipa[i].ipa != tmp->start || sorted_ipa[i].size != tmp->size)
				err++;

			i++;
		}

		hyp_spin_unlock(&handle_glist_lock);
	}

#ifdef LOG_DETAIL
	MOD_PUTS_V2("thg line:", __LINE__, err);
	//rkp_printf("%d:%d\n", __LINE__, err);
#endif

	/* Remove remaining entries */
	for (i = 0; i < count ; i++) {
		if (sorted_ipa[i].valid == true) {
			del_from_handle_glist(sorted_ipa[i].obj);
			destroy_handle_object(sorted_ipa[i].obj);
			sorted_ipa[i].valid = false;
			sorted_ipa[i].obj = NULL;
		}
	}

#ifdef LOG_DETAIL
	dump_handle_glist();

	/* Sorted result */
	for (i = 0; i < count; i++) {
		MOD_PUTS_V2("thg sorted:", i, sorted_ipa[i].ipa, sorted_ipa[i].size);
		if (sorted_ipa[i].valid)
			MOD_PUTS_V2("true");
		else
			MOD_PUTS_V2("false");
	}
#endif

	free(sorted_ipa);
	free(input_ipa);

	return err;

#undef TEST_IPA_MAX
#undef TEST_IPA_MIN
#undef TEST_IPA_MAX_SIZE
}

void handle_self_test(void)
{
#define TEST_COUNT	(64)

	int err;
	int i;
	uint32_t ipa_array[TEST_COUNT];
	uint32_t size_array[TEST_COUNT];

	/* UT-1 */
	err = test_handle_htab(TEST_COUNT);

	/* Show test result */
	if (err == 0)
		MOD_PUTS_V2("success");
	else
		MOD_PUTS_V2("fail", err);

	/* UT-2 */
	for (i = 0; i < TEST_COUNT; i++) {
		ipa_array[i] = local_get_trng();
		size_array[i] = local_get_trng();
	}

	err = test_handle_glist(TEST_COUNT, ipa_array, size_array);

	/* Show test result */
	if (err == 0)
		MOD_PUTS_V2("success");
	else
		MOD_PUTS_V2("fail", err);

#undef TEST_COUNT
}
#endif
