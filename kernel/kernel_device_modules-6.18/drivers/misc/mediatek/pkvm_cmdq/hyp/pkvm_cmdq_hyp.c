// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#include <linux/arm-smccc.h>
#include <linux/mailbox/mtk-cmdq-mailbox-ext.h>
#include <linux/delay.h>
#include <asm/kvm_pkvm_module.h>

#include "cmdq_errno.h"
#include "pkvm_cmdq_hyp.h"
#include "pkvm_cmdq_platform.h"
#include "pkvm_trustzone.h"
#include "haM4uApi.h"
#include "mdp_sec_platform.h"
#include "cmdq_sec_iwc_common.h"
#include <pkvm_sys.h>
#include <nvhe/memory.h>

#ifdef memset
#undef memset
#endif

const struct pkvm_module_ops *pkvm_cmdq_ops;

void *reserved_mem_va_base;
uint64_t reserved_mem_pa_base;

bool mtkcam_security_cam_normal_preview_support;

static struct ContextStruct gCmdqContext;
static struct list_node gCmdqFreeTask[CMDQ_MAX_SECURE_CORE_COUNT][CMDQ_MAX_SECURE_THREAD_COUNT];

uint32_t dapc_base_pa[] = {
	DAPC_BASE,
#ifdef DAPC_BASE2
	DAPC_BASE2,
#endif
#ifdef DAPC_BASE3
	DAPC_BASE3,
#endif
};

#ifdef CMDQ_SECIO_WA
#include <pkvm_mgmt/pkvm_mgmt.h>

#define SIO_READ (0)
#define SIO_WRITE (1)

#define IO_OFFSET_LIMIT (0x1000)
#define IO_ACCESS_SIZE (4)

static inline bool is_valid_offset(uint32_t offset)
{
	/* Currently, the maximum IO_SIZE is 124K in TF-A */
	if (offset >= (IO_OFFSET_LIMIT * 0x1F))
		return false;

	if ((offset % IO_ACCESS_SIZE) != 0)
		return false;

	return true;
}

static inline bool is_valid_secio_type(uint32_t type)
{
	if ((type > SECIO_INVALID) && (type < SECIO_MAX))
		return true;
	return false;
}

#define IS_NULL(p) (p == NULL)
static TZ_RESULT SECIO_ACCESS(uint32_t io_type, uint32_t dir, uint32_t offset,
	uint32_t write_val, uint32_t *read_val)
{
#undef FUNC
#define FUNC "[SECIO_ACCESS]"
	struct arm_smccc_res res;

	if (!is_valid_offset(offset))
		return TZ_RESULT_ERROR_BAD_FORMAT;
	CMDQ_MSG("io_type:%x", io_type);

	if (!is_valid_secio_type(io_type))
		return TZ_RESULT_ERROR_ACCESS_DENIED;

	if ((dir == SIO_READ) && IS_NULL(read_val))
		return TZ_RESULT_ERROR_BAD_PARAMETERS;

	if (dir == SIO_READ)
		arm_smccc_1_1_smc(MTK_SIP_HYP_SECIO_READ,
			io_type, offset, 0, 0, 0, 0, 0, &res);
	else
		arm_smccc_1_1_smc(MTK_SIP_HYP_SECIO_WRITE,
			io_type, offset, write_val, 0, 0, 0, 0, &res);

	if (dir == SIO_READ && !IS_NULL(read_val))
		*read_val = res.a1;

	return (TZ_RESULT)res.a0;
}

TZ_RESULT __SECIO_WRITE(uint32_t io_type, uint32_t reg_offset, uint32_t write_val)
{
	return SECIO_ACCESS(io_type, SIO_WRITE, reg_offset, write_val, NULL);
}

TZ_RESULT __SECIO_READ(uint32_t io_type, uint32_t reg_offset, uint32_t *read_val)
{
	return SECIO_ACCESS(io_type, SIO_READ, reg_offset, 0, read_val);
}
#endif

bool cmdq_tz_is_a_secure_thread(const uint32_t thread)
{
	if ((thread >= CMDQ_MIN_SECURE_THREAD_ID) &&
		((CMDQ_MIN_SECURE_THREAD_ID + CMDQ_MAX_SECURE_THREAD_COUNT) > thread)) {
		return true;
	}
	return false;
}



void cmdq_secmem_IOVAQuery(uint64_t *iova)
{
#define SIO_GET_IOVA (0)
#define MTK_SIP_HYP_CMDQ_CONTROL	0xC2000835
	struct arm_smccc_res res;

	arm_smccc_1_1_smc(MTK_SIP_HYP_CMDQ_CONTROL,
		SIO_GET_IOVA, 0, 0, 0, 0, 0, 0, &res);
	*iova = res.a1;
}

int32_t cmdq_pkvm_cmd_buffer_init(void)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_cmd_buffer_init]"
	struct TaskStruct *pTask;
	uint64_t pa, iova;
	int i, core;
	uint32_t *va;

	pa = reserved_mem_pa_base;
	va = (uint32_t *)reserved_mem_va_base;

#if defined(CMDQ_IOVA)
	cmdq_secmem_IOVAQuery(&iova);
	CMDQ_MSG("pre-alloc pa:%llx iova:%llx", pa, iova);
#else
	iova = 0;
#endif
	CMDQ_MSG("pre-alloc max core:%d", CMDQ_MAX_SECURE_CORE_COUNT);

	for (core = 0; core < CMDQ_MAX_SECURE_CORE_COUNT; core++) {
		for (i = 0; i < CMDQ_MAX_SECURE_THREAD_COUNT; i++) {
			CMDQ_MSG("pre-alloc hwid:%d thd:%d pa:0x%llx va:0x%llx",
				core, (CMDQ_MIN_SECURE_THREAD_ID + i), pa, (u64)va);
			CMDQ_MSG("size:0x%x", cmdq_tz_get_cmd_block_size(CMDQ_MIN_SECURE_THREAD_ID + i));
			list_for_every_entry(
				&gCmdqFreeTask[core][i], pTask, struct TaskStruct, listEntry) {
				pTask->bufferSize = cmdq_tz_get_cmd_block_size(CMDQ_MIN_SECURE_THREAD_ID + i);
#if defined(CMDQ_IOVA)
				pTask->MVABase = iova;
				/* Prevent iova overflow */
				if (unlikely(pTask->bufferSize > (~(uint64_t)0) - iova)) {
					CMDQ_ERR("iova overflow: iova=0x%llx bufferSize=0x%x", iova, pTask->bufferSize);
					return -CMDQ_ERR_NOMEM;
				}
				iova += pTask->bufferSize;
#else
				pTask->MVABase = pa;
#endif
				pTask->pVABase = va;
				pTask->PABase = pa;
				/* Check for overflow before addition */
				if (pa > (~(uint64_t)0) - pTask->bufferSize) {
					CMDQ_ERR("PA overflow: pa=0x%llx bufferSize=0x%x", pa, pTask->bufferSize);
					return -CMDQ_ERR_NOMEM;
				}
				pa += pTask->bufferSize;
				va = (uint32_t *)((uintptr_t)va + (pTask->bufferSize));
			}
		}
	}
	return 0;
}

struct ThreadStruct *cmdq_pkvm_get_thread_struct_by_id(uint32_t thread)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_get_thread_struct_by_id]"
	if (thread >= CMDQ_MAX_THREAD_COUNT) {
		CMDQ_ERR("thread:%x get failed", thread);
		return NULL;
	}

	struct ThreadStruct *pThread = &(gCmdqContext.thread[thread]);
	return pThread;
}

static void cmdqPkvmRemoveTaskByCookie(struct ThreadStruct *pThread, uint32_t index,
	enum TASK_STATE_ENUM targetTaskState)
{
#undef FUNC
#define FUNC "[cmdqPkvmRemoveTaskByCookie]"
	if (index >= CMDQ_MAX_TASK_IN_THREAD_MAX) {
		CMDQ_ERR("Invalid index:%x", index);
		return;
	}

	// check task status to prevent double clean-up thread's taskcount
	if (pThread->pCurTask[index]->taskState != TASK_STATE_BUSY) {
		CMDQ_ERR("remove task taskStatus err:%x", pThread->pCurTask[index]->taskState);
		CMDQ_ERR("thread:%p task_slot:%x targetTaskState:%x", pThread, index, targetTaskState);
		return;
	}
#if defined(CMDQ_DEBUG)
	CMDQ_ERR("remove task slot:%x targetTaskState:%x", index, targetTaskState);
#endif
	pThread->pCurTask[index]->taskState = targetTaskState;

	pThread->pCurTask[index] = NULL;
	pThread->taskCount--;
}

static void cmdq_pkvm_release_task(struct TaskStruct *pTask)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_release_task]"
	uint8_t hwid;

	if (pTask == NULL) {
		CMDQ_ERR("NULL task");
		return;
	}

	hwid = pTask->hwid;

	do {
		/* note CMD buffer life cycle aligns to path resource and */
		/* CMD mapping aligns task config in IPC thread */
		if (pTask->pVABase != 0 && pTask->throwAEE) {
			CMDQ_ERR("pTask:%p VABase:%llx", pTask, (u64)pTask->pVABase);
			CMDQ_ERR("MVABase:%llx unmap fail", pTask->MVABase);
		}

		// be carefully that list parameter order is not same as linux version
		// secure world's list: list_add_tail(list, list_node)
		list_add_tail_new(&gCmdqFreeTask[hwid][pTask->thread - CMDQ_MIN_SECURE_THREAD_ID],
			&(pTask->listEntry));

		if (!is_mdp_thread(pTask->hwid, pTask->thread)) {
			pTask->taskState = TASK_STATE_IDLE;
			pTask->thread	 = CMDQ_INVALID_THREAD;
		} else {
			pTask->taskState = TASK_STATE_MDP_RDY;
		}

	} while (0);

	if (pTask->throwAEE) {
		CMDQ_MSG("TASK release done, pTask:%p state:%x", pTask, pTask->taskState);
	}
}

static void cmdqPkvmRemoveTaskByCookieAndRelease(
		struct TaskStruct *pTask, uint32_t thread, uint32_t cookie,
		enum TASK_STATE_ENUM targetTaskState)
{
#undef FUNC
#define FUNC "[cmdqPkvmRemoveTaskByCookieAndRelease]"
	struct ThreadStruct *pThread = cmdq_pkvm_get_thread_struct_by_id(thread);

	if (pTask->throwAEE) {
		CMDQ_MSG("update and release task:%p", pTask);
		CMDQ_MSG("status:%x thread:%d cookie:%x", targetTaskState, thread, cookie);
	}

	/* update to task done status, and remove it from thread array */
	if (pThread && cookie < cmdq_tz_get_max_task_in_thread(thread))
		cmdqPkvmRemoveTaskByCookie(pThread, cookie, targetTaskState);

	/* release pTask, and add to free list */
	cmdq_pkvm_release_task(pTask);
}

int32_t cmdq_pkvm_map_task_command_buffer_VA(struct TaskStruct *pTask)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_map_task_command_buffer_VA]"
	CMDQ_MSG("CMDQ_MAP: VA:%llx", (u64)pTask->pVABase);
	CMDQ_MSG("PA:%llx size:%x thread:%d", pTask->PABase, pTask->bufferSize, pTask->thread);
	pTask->pCMDEnd = pTask->pVABase + (pTask->commandSize / sizeof(pTask->pVABase[0])) - 1;

	CMDQ_MSG("cmd size:%u CMDQ_MAP: cmd_end:%llx", pTask->commandSize, (u64)pTask->pCMDEnd);
	return 0;
}

int cmdq_task_append_command(struct TaskStruct *task,
	uint16_t arg_c, uint16_t arg_b, uint16_t arg_a, uint8_t s_op,
	uint8_t arg_c_type, uint8_t arg_b_type, uint8_t arg_a_type, uint8_t op)
{
	struct cmdq_instruction *cmdq_inst =
		(struct cmdq_instruction *)(task->pCMDEnd + 1);

	if (task->commandSize >= cmdq_tz_get_cmd_block_size(task->thread))
		return -ENOMEM;

	cmdq_inst->op = op;
	cmdq_inst->arg_a_type = arg_a_type;
	cmdq_inst->arg_b_type = arg_b_type;
	cmdq_inst->arg_c_type = arg_c_type;
	cmdq_inst->s_op = s_op;
	cmdq_inst->arg_a = arg_a;
	cmdq_inst->arg_b = arg_b;
	cmdq_inst->arg_c = arg_c;

	task->commandSize += CMDQ_INST_SIZE;
	task->pCMDEnd += 2;

	return 0;
}

int cmdq_task_poll(struct TaskStruct *task, u32 value, u32 addr, u32 mask,
	u8 reg_gpr)
{
	s32 err;
	u8 use_mask = 0;

	if (mask != 0xffffffff) {
		err = cmdq_task_append_command(task, CMDQ_GET_ARG_C(~mask),
			CMDQ_GET_ARG_B(~mask), 0, 0, 0, 0, 0, CMDQ_CODE_MASK);
		if (err != 0)
			return err;
		use_mask = 1;
	}

	/* Move extra handle APB address to GPR */
	err = cmdq_task_append_command(task, CMDQ_GET_ARG_C(addr),
		CMDQ_GET_ARG_B(addr), 0, reg_gpr,
		0, 0, 1, CMDQ_CODE_MOVE);

	err = cmdq_task_append_command(task, CMDQ_GET_ARG_C(value),
		CMDQ_GET_ARG_B(value), use_mask, reg_gpr,
		0, 0, 1, CMDQ_CODE_POLL);

	return err;
}

int cmdq_task_wfe(struct TaskStruct *task, uint16_t event)
{
	uint32_t arg_b;

	if (event >= CMDQ_EVENT_MAX)
		return -EINVAL;

	/*
	 * WFE arg_b
	 * bit 0-11: wait value
	 * bit 15: 1 - wait, 0 - no wait
	 * bit 16-27: update value
	 * bit 31: 1 - update, 0 - no update
	 */
	arg_b = CMDQ_WFE_UPDATE | CMDQ_WFE_WAIT | CMDQ_WFE_WAIT_VALUE;
	return cmdq_task_append_command(task, CMDQ_GET_ARG_C(arg_b),
		CMDQ_GET_ARG_B(arg_b), event,
		0, 0, 0, 0, CMDQ_CODE_WFE);
}
EXPORT_SYMBOL(cmdq_task_wfe);


int cmdq_task_set_event(struct TaskStruct *task, uint16_t event)
{
	uint32_t arg_b;

	if (event >= CMDQ_EVENT_MAX)
		return -EINVAL;

	arg_b = CMDQ_WFE_UPDATE | CMDQ_WFE_UPDATE_VALUE;
	return cmdq_task_append_command(task, CMDQ_GET_ARG_C(arg_b),
		CMDQ_GET_ARG_B(arg_b), event,
		0, 0, 0, 0, CMDQ_CODE_WFE);
}
EXPORT_SYMBOL(cmdq_task_set_event);


int cmdq_task_clear_event(struct TaskStruct *task, uint16_t event)
{
	if (event >= CMDQ_EVENT_MAX)
		return -EINVAL;

	return cmdq_task_append_command(task, CMDQ_GET_ARG_C(((uint32_t)CMDQ_WFE_UPDATE)),
		CMDQ_GET_ARG_B(((uint32_t)CMDQ_WFE_UPDATE)), event,
		0, 0, 0, 0, CMDQ_CODE_WFE);
}

int cmdq_task_handshake_event(struct TaskStruct *task, uint32_t event)
{
	u32 shake_bit;

	if (event < CMDQ_EVENT_HANDSHAKE || event > (CMDQ_EVENT_HANDSHAKE + 31))
		return -EINVAL;

	shake_bit = (1U) << (event - CMDQ_EVENT_HANDSHAKE);

	return cmdq_task_assign_command(task, CMDQ_HANDSHAKE_REG, shake_bit);
}

int cmdq_task_jump(struct TaskStruct *task, uint32_t offset)
{
	uint32_t off = offset >> 3;

	return cmdq_task_append_command(task, CMDQ_GET_ARG_C(off),
		CMDQ_GET_ARG_B(off), 0, 0, 0, 0, 0, CMDQ_CODE_JUMP);
}

int cmdq_task_jump_addr(struct TaskStruct *task,
	uint64_t addr)
{
	uint64_t to_addr = CMDQ_PKVM_REG_SHIFT_ADDR(addr);

	return cmdq_task_append_command(task, CMDQ_GET_ARG_C(to_addr),
		CMDQ_GET_ARG_B(to_addr), 1, 0, 0, 0, 0, CMDQ_CODE_JUMP);
}

int cmdq_task_cond_jump(struct TaskStruct *task,
	u16 offset_reg_idx,
	struct cmdq_operand *left_operand,
	struct cmdq_operand *right_operand,
	enum CMDQ_CONDITION_ENUM condition_operator)
{
	u32 left_idx_value;
	u32 right_idx_value;

	if (!left_operand || !right_operand)
		return -EINVAL;

	if (condition_operator < 0 || condition_operator >= CMDQ_CONDITION_MAX)
		return -EINVAL;

	left_idx_value = CMDQ_OPERAND_GET_IDX_VALUE(left_operand);
	right_idx_value = CMDQ_OPERAND_GET_IDX_VALUE(right_operand);

	return cmdq_task_append_command(task, right_idx_value, left_idx_value,
		offset_reg_idx, condition_operator,
		CMDQ_OPERAND_TYPE(right_operand),
		CMDQ_OPERAND_TYPE(left_operand),
		CMDQ_REG_TYPE, CMDQ_CODE_JUMP_C_ABSOLUTE);
}

int cmdq_task_finalize_loop(struct TaskStruct *task)
{
#define CMDQ_EOC_IRQ_EN (0)
	int err = 0;

	err = cmdq_task_append_command(task, CMDQ_GET_ARG_C(CMDQ_EOC_IRQ_EN),
		CMDQ_GET_ARG_B(CMDQ_EOC_IRQ_EN), 0, 0, 0, 0, 0, CMDQ_CODE_EOC);
	if (err)
		return err;

	return cmdq_task_jump_addr(task, task->MVABase);
}

int cmdq_task_assign_command(struct TaskStruct *task,
	uint16_t reg_idx, uint32_t value)
{
	return cmdq_task_append_command(task, CMDQ_GET_ARG_C(value),
		CMDQ_GET_ARG_B(value), reg_idx,
		CMDQ_LOGIC_ASSIGN, CMDQ_IMMEDIATE_VALUE,
		CMDQ_IMMEDIATE_VALUE, CMDQ_REG_TYPE,
		CMDQ_CODE_LOGIC);
}

int cmdq_task_store_value_reg(struct TaskStruct *task, u16 indirect_dst_reg_idx,
	u16 dst_addr_low, u16 indirect_src_reg_idx, u32 mask)
{
	int err = 0;
	enum cmdq_code op = CMDQ_CODE_WRITE_S;

	if (indirect_dst_reg_idx > 0x1F)
		return -EINVAL;

	if (mask != 0xffffffff) {
		err = cmdq_task_append_command(task, CMDQ_GET_ARG_C(~mask),
			CMDQ_GET_ARG_B(~mask), 0, 0, 0, 0, 0, CMDQ_CODE_MASK);
		if (err != 0)
			return err;

		op = CMDQ_CODE_WRITE_S_W_MASK;
	}

	if (dst_addr_low) {
		return cmdq_task_append_command(task, 0, indirect_src_reg_idx,
			dst_addr_low, indirect_dst_reg_idx,
			CMDQ_IMMEDIATE_VALUE, CMDQ_REG_TYPE,
			CMDQ_IMMEDIATE_VALUE, op);
	}

	return cmdq_task_append_command(task, 0,
		indirect_src_reg_idx, indirect_dst_reg_idx, 0,
		CMDQ_IMMEDIATE_VALUE, CMDQ_REG_TYPE, CMDQ_REG_TYPE, op);
}

int cmdq_task_store_value(struct TaskStruct *task,
	uint16_t indirect_dst_reg_idx, uint16_t dst_addr_low,
	uint32_t value, uint32_t mask)
{
	int err = 0;
	enum cmdq_code op = CMDQ_CODE_WRITE_S;

	if (indirect_dst_reg_idx > 0x1F)
		return -EINVAL;

	if (mask != UINT_MAX) {
		err = cmdq_task_append_command(task, CMDQ_GET_ARG_C(~mask),
			CMDQ_GET_ARG_B(~mask), 0, 0, 0, 0, 0, CMDQ_CODE_MOVE);
		if (err != 0)
			return err;

		op = CMDQ_CODE_WRITE_S_W_MASK;
	}

	return cmdq_task_append_command(task, CMDQ_GET_ARG_C(value),
		CMDQ_GET_ARG_B(value), dst_addr_low,
		indirect_dst_reg_idx, CMDQ_IMMEDIATE_VALUE,
		CMDQ_IMMEDIATE_VALUE, CMDQ_IMMEDIATE_VALUE, op);
}

int cmdq_task_read_addr(struct TaskStruct *task,
	uint64_t addr, uint16_t dst_reg_idx)
{
	int err = 0;

	err = cmdq_task_assign_command(task, CMDQ_SPR_FOR_TEMP,
		CMDQ_GET_ADDR_HIGH(addr));
	if (err != 0)
		return err;

	return cmdq_task_append_command(task, 0,
		CMDQ_GET_ADDR_LOW(addr), dst_reg_idx,
		CMDQ_SPR_FOR_TEMP, CMDQ_IMMEDIATE_VALUE,
		CMDQ_IMMEDIATE_VALUE, CMDQ_REG_TYPE,
		CMDQ_CODE_READ_S);
}

int cmdq_task_read(struct TaskStruct *task,
	uint64_t src_addr, uint16_t dst_reg_idx)
{
	return cmdq_task_read_addr(task, src_addr, dst_reg_idx);
}

int cmdq_task_write_reg_addr(struct TaskStruct *task, uint64_t addr,
	u16 src_reg_idx, u32 mask)
{
	const u16 dst_reg_idx = CMDQ_SPR_FOR_TEMP;

	cmdq_task_assign_command(task, CMDQ_SPR_FOR_TEMP, CMDQ_GET_ADDR_HIGH(addr));

	return cmdq_task_store_value_reg(task, dst_reg_idx,
		CMDQ_GET_ADDR_LOW(addr), src_reg_idx, mask);
}

int cmdq_task_write_value_addr(struct TaskStruct *task,
	uint64_t addr, uint32_t value, uint32_t mask)
{
#undef FUNC
#define FUNC "[cmdq_task_write_value_addr]"
	int err = 0;

	err = cmdq_task_assign_command(task, CMDQ_SPR_FOR_TEMP,
		CMDQ_GET_ADDR_HIGH(addr));
	if (err != 0)
		return err;

	if (addr < 0x20000) {
		CMDQ_ERR("addr cmd failed:%llx", addr);
	}

	return cmdq_task_store_value(task, CMDQ_SPR_FOR_TEMP,
		CMDQ_GET_ADDR_LOW(addr), value, mask);
}

int cmdq_task_write_indriect(struct TaskStruct *task, struct cmdq_base *clt_base,
	uint64_t addr, u16 src_reg_idx, u32 mask)
{
	return cmdq_task_write_reg_addr(task, addr, src_reg_idx, mask);
}

int32_t cmdq_core_insert_security_instruction(struct TaskStruct *pTask, uint32_t regAddr, uint32_t value, uint32_t mask)
{
	const uint32_t originalSize = pTask->commandSize;
	/* be careful that subsys encoding position is different among platforms */
	int32_t offset;
	enum cmdq_code op = CMDQ_CODE_WRITE_S;
	int err = 0;

	err = cmdq_task_assign_command(pTask, CMDQ_SPR_FOR_TEMP,
		CMDQ_GET_ADDR_HIGH(regAddr));
	if (err != 0)
		return err;

	/* write with mask */
	if (mask != 0xFFFFFFFF) {
		err = cmdq_task_append_command(pTask, CMDQ_GET_ARG_C(~mask),
			CMDQ_GET_ARG_B(~mask), 0, 0, 0, 0, 0, CMDQ_CODE_MOVE);
		if (err != 0)
			return err;

		op = CMDQ_CODE_WRITE_S_W_MASK;
	}

	err = cmdq_task_append_command(pTask, CMDQ_GET_ARG_C(value),
		CMDQ_GET_ARG_B(value), CMDQ_GET_ADDR_LOW(regAddr),
		CMDQ_SPR_FOR_TEMP, CMDQ_IMMEDIATE_VALUE,
		CMDQ_IMMEDIATE_VALUE, CMDQ_IMMEDIATE_VALUE, op);
	if (err != 0)
		return err;

	/* calculate added command length */
	if (pTask->commandSize < originalSize) {
		CMDQ_ERR("commandSize decreased: %u -> %u", originalSize, pTask->commandSize);
		return -EINVAL;
	}
	{
		const uint32_t diff = pTask->commandSize - originalSize;

		if (diff > 0x7FFFFFFF) {
			CMDQ_ERR("commandSize increase too large: %u (max %d)", diff, 0x7FFFFFFF);
			return -EINVAL;
		}
		offset = (int32_t)diff;
	}

	return offset;
}


int cmdq_task_logic_command(struct TaskStruct *task, enum CMDQ_LOGIC_ENUM s_op,
	u16 result_reg_idx,
	struct cmdq_operand *left_operand,
	struct cmdq_operand *right_operand)
{
	u32 left_idx_value;
	u32 right_idx_value;

	if (!left_operand || !right_operand)
		return -EINVAL;

	left_idx_value = CMDQ_OPERAND_GET_IDX_VALUE(left_operand);
	right_idx_value = CMDQ_OPERAND_GET_IDX_VALUE(right_operand);

	return cmdq_task_append_command(task, right_idx_value, left_idx_value,
		result_reg_idx, s_op, CMDQ_OPERAND_TYPE(right_operand),
		CMDQ_OPERAND_TYPE(left_operand), CMDQ_REG_TYPE,
		CMDQ_CODE_LOGIC);
}

uint64_t *cmdq_task_get_va_by_offset(struct TaskStruct *task, uint32_t offset)
{
	return (uint64_t *)(task->pVABase + (offset / sizeof(task->pVABase[0])));
}

uint64_t cmdq_task_get_pa_by_offset(struct TaskStruct *task, uint32_t offset)
{
#undef FUNC
#define FUNC "[cmdq_task_get_pa_by_offset]"
	if (task->MVABase > (~(u64)0) - offset) {
		CMDQ_ERR("task->MVABase > UINT64_MAX - offset MVABase:%llx offset:%x",
			task->MVABase, offset);
		return 0;
	}

	return task->MVABase + offset;
}

uint64_t cmdq_task_get_curr_pa(struct TaskStruct *task)
{
#undef FUNC
#define FUNC "[cmdq_task_get_curr_pa]"
    /* Prevent unsigned integer overflow when adding commandSize to MVABase */
	if (task->MVABase > (~(u64)0) - task->commandSize) {
		CMDQ_ERR("MVA_Base(%llx) + commandSiz(%u) overflow",
			task->MVABase, task->commandSize);
		return 0;
	}
	return task->MVABase + task->commandSize;
}

#define CMDQ_TPR_TIMEOUT_EN		0xDC
#define CMDQ_POLL_TICK			312


int cmdq_task_sleep(struct TaskStruct *task, u16 tick, u16 reg_gpr)
{
#undef FUNC
#define FUNC "[cmdq_task_sleep]"
	struct cmdq_operand lop, rop;
	u32 timeout_en;
	u16 tpr_en;
	u16 event;
	u32 end_addr_mark;
	u64 *inst;
	uint32_t base;

	if (!task)
		return -(CMDQ_ERR_BAD_PARAM);
	base = cmdq_get_base_by_hwid(task->hwid);

	if (!base)
		return -(CMDQ_ERR_BAD_PARAM);

	if (reg_gpr > CMDQ_GPR_MAX) {
		CMDQ_ERR("reg_gpr > CMDQ_GPR_MAX, input_gpr:%x", reg_gpr);
		return -(CMDQ_ERR_BAD_PARAM);
	}
	timeout_en = base + CMDQ_TPR_TIMEOUT_EN;


	tpr_en = (1U) << reg_gpr;
	event = (u16)CMDQ_EVENT_GPR_TIMER + reg_gpr;


	/* set target gpr value to max to avoid event trigger
	 * before new value write to gpr
	 */
	lop.reg = true;
	lop.idx = CMDQ_TPR_ID;
	rop.reg = false;
	rop.value = 1;

	cmdq_task_logic_command(task, CMDQ_LOGIC_SUBTRACT,
		((u16)CMDQ_GPR_CNT_ID) + reg_gpr, &lop, &rop);

	lop.reg = true;
	lop.idx = CMDQ_CPR_TPR_MASK;
	rop.reg = false;
	rop.value = tpr_en;
	cmdq_task_logic_command(task, CMDQ_LOGIC_OR, CMDQ_CPR_TPR_MASK,
		&lop, &rop);
	cmdq_task_write_indriect(task, NULL, timeout_en, CMDQ_CPR_TPR_MASK, ~0U);

	cmdq_task_read(task, timeout_en, CMDQ_SPR_FOR_TEMP);
	cmdq_task_clear_event(task, event);

	if (tick < U16_MAX) {
		lop.reg = true;
		lop.idx = CMDQ_TPR_ID;
		rop.reg = false;
		rop.value = tick;

		cmdq_task_logic_command(task, CMDQ_LOGIC_ADD,
			((u16)CMDQ_GPR_CNT_ID) + reg_gpr, &lop, &rop);
	} else {
		cmdq_task_assign_command(task, CMDQ_SPR_FOR_TEMP, tick);
		lop.reg = true;
		lop.idx = CMDQ_TPR_ID;
		rop.reg = true;
		rop.value = CMDQ_SPR_FOR_TEMP;
		cmdq_task_logic_command(task, CMDQ_LOGIC_ADD,
			((u16)CMDQ_GPR_CNT_ID) + reg_gpr, &lop, &rop);
	}

	cmdq_task_assign_command(task, CMDQ_SPR_FOR_TEMP, 0);

	if (task->commandSize < CMDQ_INST_SIZE) {
		CMDQ_ERR("task->commandSize < CMDQ_INST_SIZE");
		return -(CMDQ_ERR_BAD_PARAM);
	}

	end_addr_mark = (u32)(task->commandSize - CMDQ_INST_SIZE);

	lop.reg = true;
	lop.idx = CMDQ_TPR_ID;
	rop.reg = true;
	rop.idx = ((u16)CMDQ_GPR_CNT_ID) + reg_gpr;

	cmdq_task_logic_command(task, CMDQ_LOGIC_SUBTRACT,
		CMDQ_THR_SPR_IDX1, &lop, &rop);
	cmdq_task_assign_command(task, CMDQ_CPR_OVERFLOW_CHK, 0x80000000);

	lop.reg = true;
	lop.idx = CMDQ_THR_SPR_IDX1;
	rop.reg = true;
	rop.idx = CMDQ_CPR_OVERFLOW_CHK;
	cmdq_task_cond_jump(task, CMDQ_SPR_FOR_TEMP, &lop, &rop,
		CMDQ_LESS_THAN_AND_EQUAL);

	cmdq_task_assign_command(task, CMDQ_CPR_SLP_GPR_MAX, 0xFFFFFF00);
	lop.reg = true;
	lop.idx = ((u16)CMDQ_GPR_CNT_ID) + reg_gpr;
	rop.reg = true;
	rop.idx = CMDQ_CPR_SLP_GPR_MAX;

	cmdq_task_cond_jump(task, CMDQ_SPR_FOR_TEMP, &lop, &rop,
		CMDQ_GREATER_THAN_AND_EQUAL);

	cmdq_task_wfe(task, event);

	/* read current buffer pa as end mark and fill preview assign */
	inst = cmdq_task_get_va_by_offset(task, end_addr_mark);

	*inst |= CMDQ_PKVM_REG_SHIFT_ADDR(cmdq_task_get_curr_pa(task));

	lop.reg = true;
	lop.idx = CMDQ_CPR_TPR_MASK;
	rop.reg = false;
	rop.value = ~tpr_en;
	cmdq_task_logic_command(task, CMDQ_LOGIC_AND, CMDQ_CPR_TPR_MASK,
		&lop, &rop);

	return 0;
}

int cmdq_task_poll_timeout(struct TaskStruct *task, u32 value,
	phys_addr_t addr, u32 mask, u16 count, u16 reg_gpr)
{
#undef FUNC
#define FUNC "[cmdq_task_poll_timeout]"
	const u16 reg_tmp = CMDQ_SPR_FOR_TEMP;
	const u16 reg_val = CMDQ_THR_SPR_IDX1;
	const u16 reg_poll = CMDQ_THR_SPR_IDX2;
	u16 reg_counter;
	u32 begin_mark, end_addr_mark, shift_pa;
	uint64_t cmd_pa;
	struct cmdq_operand lop, rop;
	struct cmdq_instruction *inst;

	reg_counter = CMDQ_THR_SPR_IDX3;

	/* init loop counter as 0, counter can be count poll limit or debug */
	cmdq_task_assign_command(task, reg_counter, 0);

	/* assign compare value as compare target later */
	cmdq_task_assign_command(task, reg_val, value);

	/* mark begin offset of this operation */

	cmdq_task_read_addr(task, addr, reg_poll);

	if (task->commandSize < CMDQ_INST_SIZE) {
		CMDQ_ERR("task->commandSize < CMDQ_INST_SIZE");
		return -(CMDQ_ERR_BAD_PARAM);
	}
	begin_mark = (u32)(task->commandSize - CMDQ_INST_SIZE);
	/* mask it */
	if (mask != UINT_MAX) {
		lop.reg = true;
		lop.idx = reg_poll;
		rop.reg = true;
		rop.idx = reg_tmp;

		cmdq_task_assign_command(task, reg_tmp, mask);
		cmdq_task_logic_command(task, CMDQ_LOGIC_AND, reg_poll,
			&lop, &rop);
	}

	/* assign temp spr as empty, shoudl fill in end addr later */
	cmdq_task_assign_command(task, reg_tmp, 0);
	if (task->commandSize < CMDQ_INST_SIZE) {
		CMDQ_ERR("task->commandSize < CMDQ_INST_SIZE");
		return -(CMDQ_ERR_BAD_PARAM);
	}
	end_addr_mark = (u32)(task->commandSize - CMDQ_INST_SIZE);

	/* compare and jump to end if equal
	 * note that end address will fill in later into last instruction
	 */
	lop.reg = true;
	lop.idx = reg_poll;
	rop.reg = true;

	rop.idx = reg_val;

	cmdq_task_cond_jump(task, reg_tmp, &lop, &rop, CMDQ_EQUAL);

	/* check if timeup and inc counter */
	if (count != U16_MAX) {
		lop.reg = true;
		lop.idx = reg_counter;
		rop.reg = false;
		rop.value = count;
		cmdq_task_cond_jump(task, reg_tmp, &lop, &rop,
			CMDQ_GREATER_THAN_AND_EQUAL);
	}

	/* always inc counter */
	lop.reg = true;
	lop.idx = reg_counter;
	rop.reg = false;
	rop.value = 1;
	cmdq_task_logic_command(task, CMDQ_LOGIC_ADD, reg_counter, &lop,
		&rop);

	cmdq_task_sleep(task, CMDQ_POLL_TICK, reg_gpr);

	cmd_pa = cmdq_task_get_pa_by_offset(task, begin_mark);
	cmdq_task_jump_addr(task, cmd_pa);

	/* read current buffer pa as end mark and fill preview assign */
	cmd_pa = cmdq_task_get_curr_pa(task);
	inst = (struct cmdq_instruction *)cmdq_task_get_va_by_offset(
		task, end_addr_mark);

	if (inst->op == CMDQ_CODE_JUMP) {
		inst = (struct cmdq_instruction *)cmdq_task_get_va_by_offset(
			task, end_addr_mark + CMDQ_INST_SIZE);
	}
	shift_pa = (u32)CMDQ_PKVM_REG_SHIFT_ADDR(cmd_pa);

	inst->arg_b = CMDQ_GET_ARG_B(shift_pa);
	inst->arg_c = CMDQ_GET_ARG_C(shift_pa);

	return 0;
}

static uint16_t dapc_sys_cnt[DAPC_SYS_CNT + 1] = {
	0,
	CMDQ_DAPC_SYS1_CNT,
#ifdef CMDQ_DAPC_SYS2_CNT
	CMDQ_DAPC_SYS2_CNT,
#endif
#ifdef CMDQ_DAPC_SYS3_CNT
	CMDQ_DAPC_SYS3_CNT,
#endif
};

static uint32_t g_mask[CMDQ_MAX_DAPC_COUNT] = {0};
static uint32_t g_enables[CMDQ_MAX_DAPC_COUNT] = {0};
static uint8_t g_dapc_sys[CMDQ_MAX_DAPC_COUNT] = {0};
static uint32_t g_dapc_reg_offset[CMDQ_MAX_DAPC_COUNT] = {0};
static bool g_index[CMDQ_MAX_DAPC_COUNT] = {false};

enum CMDQ_M4U_MACRO {CMDQ_M4U_MMU, CMDQ_M4U_SEC, CMDQ_M4U_BIT, CMDQ_M4U_DOMAIN, CMDQ_M4U_BOUND};
static int32_t cmdq_tz_check_port_security_reg_impl(
	struct TaskStruct *pTask, bool enable, bool useCmdq, uint32_t port, uint32_t sec_id,
	enum CMDQ_M4U_MACRO m4u, uint32_t reg, uint32_t value, uint32_t mask)
{
#undef FUNC
#define FUNC "[cmdq_tz_check_port_security_reg_impl]"
	int32_t ret = 0;

	if (!reg) {
		CMDQ_ERR("reg is 0");
		return 0;
	}

	if (useCmdq)
		ret = cmdq_core_insert_security_instruction(pTask, reg, value, mask);
#if defined(CMDQ_DEBUG)
	CMDQ_MSG("m4u:%llx reg:%llx value:%llx mask:%llx", m4u, reg, value, mask);
	CMDQ_MSG("ret:%llx sec_id:%llx", ret, pTask->sec_id);
#endif
	if (!useCmdq && !ret)
		return 1;
	return ret;
}
/* Set port security protection for MDP and Display.
 * Parameter:
 *     pTask: [IN] current protect task
 *     enable: [IN] enable/disable port
 *     useCmdq: [IN] use cmdq or use CPU to set register
 *     port: [IN] m4u enumerate port
 * Return:
 *     insert instruction offset
 */
static int32_t cmdq_tz_set_port_security_reg_impl(struct TaskStruct *pTask, bool enable, bool useCmdq,
	uint32_t port, uint32_t sec_id)
{
	uint32_t reg = 0, mask = 0, value = 0;
	int32_t offset = 0;
	int32_t ret;

	value = enable ? 0xFFFFFFFF : 0;
	M4U_SEC_CONFIG(port, reg, mask, value);
	ret = cmdq_tz_check_port_security_reg_impl(
		pTask, enable, useCmdq, port, sec_id, CMDQ_M4U_SEC, reg, value, mask);
	if (ret < 0)
		return ret;
	if (ret > 0) {
		if (offset > 0x7FFFFFFF - ret)
			return -(CMDQ_ERR_INSERT_PORT_SECURITY_INSTR_FAILED);
		offset += ret;
	}

	value = enable ? 0xFFFFFFFF : 0;
	M4U_GET_DOMAIN(sec_id, port, reg, value, mask);
	if (m4u_larb_port_without_aid(port)) {
		ret = cmdq_tz_check_port_security_reg_impl(
			pTask, enable, useCmdq, port, sec_id, CMDQ_M4U_DOMAIN, reg, value, mask);
		if (ret < 0)
			return ret;
		if (ret > 0) {
			if (offset > 0x7FFFFFFF - ret)
				return -(CMDQ_ERR_INSERT_PORT_SECURITY_INSTR_FAILED);
			offset += ret;
		}
	}

	return offset;
}

/* Get write register and mask of port security protection for MDP and Display and set.
 * Parameter:
 *     pTask: [IN] current protect task
 *     enable: [IN] enable/disable port
 *     useCmdq: [IN] use cmdq or use CPU to set register
 * Return:
 *     insert instruction offset
 */
int32_t cmdq_tz_set_port_security_reg(struct TaskStruct *pTask, bool enable, bool useCmdq)
{
	int32_t offset = 0;
	int32_t ret;
	uint64_t engineFlag = pTask->enginesNeedPortSecurity;
	uint32_t sec_id;
	uint32_t i, SecIdTblIdx;

	for (i = 0; i < ARRAY_SIZE(mdp_secure_port); i++) {
		if (!(engineFlag & mdp_secure_port[i].engine_flag))
			continue;
		sec_id = pTask->sec_id;
		for(SecIdTblIdx = 0; SecIdTblIdx < pTask->SecIdTblLength &&
		    SecIdTblIdx < CMDQ_IWC_MAX_ADDR_LIST_LENGTH; SecIdTblIdx++) {
			if(pTask->pSecIdTbl[SecIdTblIdx].port == mdp_secure_port[i].port) {
				sec_id = pTask->pSecIdTbl[SecIdTblIdx].sec_id;
				break;
			}
		}

		ret = cmdq_tz_set_port_security_reg_impl(pTask, enable,
			useCmdq, mdp_secure_port[i].port, sec_id);

		if (ret < 0)
			return ret;

		if (ret > 0) {
			if (offset > 0x7FFFFFFF - ret)
				return -(CMDQ_ERR_INSERT_PORT_SECURITY_INSTR_FAILED);
			offset += ret;
		}
	}

	if (!offset)
		return -(CMDQ_ERR_INSERT_PORT_SECURITY_INSTR_FAILED);

	return offset;
}

int32_t cmdq_tz_set_dapc_security_reg(struct TaskStruct *task, bool enable, bool use_cmdq)
{
#undef FUNC
#define FUNC "[cmdq_tz_set_dapc_security_reg]"
	uint64_t engine_flag = task->enginesNeedDAPC;
	uint32_t disabled = 0x0;
	uint32_t i, value = 0;
	int32_t offset = 0;
	uint32_t module_bit = 0x3;
	uint32_t enable_bit = 0x2;
	uint32_t sys_idx, dapc_offset;
	uint32_t count = ARRAY_SIZE(mdp_dapc_engines);

	for (i = 0; i < count; i++) {
		if (!(engine_flag & mdp_dapc_engines[i].engine_flag))
			continue;
		dapc_offset = 0;
		for (sys_idx = 0; sys_idx <= mdp_dapc_engines[i].sys; sys_idx++) {
			if (dapc_sys_cnt[sys_idx] > UINT_MAX - dapc_offset) {
				CMDQ_ERR("dapc_offset overflow detected");
				return -(CMDQ_ERR_SECURITY_INVALID_DAPC_FALG);
			}
			dapc_offset += dapc_sys_cnt[sys_idx];
			if (dapc_offset >= CMDQ_MAX_DAPC_COUNT) {
				CMDQ_ERR("dapc_offset overflow: %u >= %u",
					dapc_offset, CMDQ_MAX_DAPC_COUNT);
				return -(CMDQ_ERR_SECURITY_INVALID_DAPC_FALG);
			}
		}
		dapc_offset += mdp_dapc_engines[i].dapc_reg_offset;
		if (dapc_offset >= CMDQ_MAX_DAPC_COUNT) {
			CMDQ_ERR("dapc_offset overflow after reg_offset: %u >= %u",
				dapc_offset, CMDQ_MAX_DAPC_COUNT);
			return -(CMDQ_ERR_SECURITY_INVALID_DAPC_FALG);
		}
		g_dapc_reg_offset[dapc_offset] = mdp_dapc_engines[i].dapc_reg_offset;
		g_dapc_sys[dapc_offset] = mdp_dapc_engines[i].sys;
		if (mdp_dapc_engines[i].dapc_level == 2) /* 2nd dapc use 0x1 */
			g_mask[dapc_offset] |= (0x1U) << mdp_dapc_engines[i].bit;
		else
			g_mask[dapc_offset] |=
				module_bit << mdp_dapc_engines[i].bit;
		g_enables[dapc_offset] |=
			enable_bit << mdp_dapc_engines[i].bit;
		g_index[dapc_offset] = true;
	}
	for (i = 0; i < CMDQ_MAX_DAPC_COUNT; i++) {
		if (!g_index[i])
			continue;

		if (g_dapc_reg_offset[i] > UINT_MAX / 4U ||
		    dapc_base_pa[g_dapc_sys[i]] > UINT_MAX - g_dapc_reg_offset[i] * 4U) {
			CMDQ_ERR("DAPC_REG_PA overflow: base=0x%x offset=%u",
				dapc_base_pa[g_dapc_sys[i]], g_dapc_reg_offset[i]);
			return -(CMDQ_ERR_SECURITY_INVALID_DAPC_FALG);
		}

		value = enable ? g_enables[i] : disabled;
		if (use_cmdq) {
			int32_t ret;

			ret = cmdq_core_insert_security_instruction(
				task, DAPC_REG_PA(g_dapc_sys[i],
				g_dapc_reg_offset[i]), value, g_mask[i]);
			if (ret < 0)
				return ret;
			if (offset > 0x7FFFFFFF - ret)
				return -(CMDQ_ERR_INSERT_DAPC_INSTR_FAILED);
			offset += ret;
		}
#if defined(CMDQ_DEBUG)
		CMDQ_MSG("DAPC_REG_PA:%llx value:%llx mask:%llx",
			DAPC_REG_PA(g_dapc_sys[i], g_dapc_reg_offset[i]), value, g_mask[i]);
#endif
	}

	return offset;
}

void cmdqUtilPrintHexDump(const char *prefix_str, uint32_t *buf,
	uint32_t len, uint64_t pa)
{
#undef FUNC
#define FUNC "[cmdqUtilPrintHexDump]"
	uint32_t i;
	struct cmdq_instruction *cmdq_inst;

	if (!buf)
		return;

	CMDQ_ERR("hex dump, buf:%llx, len:%llx", buf, len);
	for (i = 0; i < (len/CMDQ_INST_SIZE); i++) {
		cmdq_inst = (struct cmdq_instruction *)(buf + i*2);
		CMDQ_ERR("cmd %llx %llx %llx",
			pa + CMDQ_INST_SIZE * i, (u64)(buf + i*2), (*(u64 *)cmdq_inst));
	}
}

struct TaskStruct *cmdq_pkvm_acquire_task_with_metadata(uint32_t hwid_thrd,
		uint32_t cookie, uint32_t scenario)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_acquire_task_with_metadata]"
	struct TaskStruct *pTask = NULL;
	struct ThreadStruct *pThread = NULL;
	uint32_t taskID, threadID, thread, max_task = 0;
	int32_t status;
	uint8_t hwid;

	thread = CMDQ_GET_THREAD(hwid_thrd);
	hwid = (uint8_t)CMDQ_GET_HWID(hwid_thrd);

	CMDQ_MSG("acquire task hwid:%x", hwid);
	CMDQ_MSG("thread:%x COOKIE:%x SCENARIO:%x", thread, cookie, scenario);

	do {
		pThread = cmdq_pkvm_get_thread_struct_by_id(thread);
		if (pThread == NULL)
			break;

		max_task = cmdq_tz_get_max_task_in_thread(thread);
		if (max_task == 0) {
			CMDQ_ERR("Invalid max_task:%x or cookie:%x", max_task, cookie);
			return pTask;
		}

		/* Use unsigned types to avoid signed integer overflow in modulo operation */
		taskID = cookie % max_task;
		pTask = pThread->pCurTask[taskID];

		if (pTask == NULL)
			break;

		cmdqPkvmRemoveTaskByCookieAndRelease(pTask, thread, taskID, TASK_STATE_DONE);
	} while (0);

	threadID = thread - CMDQ_MIN_SECURE_THREAD_ID;
	pTask = list_peek_head_type(&gCmdqFreeTask[hwid][threadID], struct TaskStruct, listEntry);
	if (is_mdp_thread(hwid, thread) && pTask && pTask->taskState == TASK_STATE_MDP_RDY) {
		/* remove task form free list*/
		list_delete(&(pTask->listEntry));
		CMDQ_MSG("select init done task");
		return pTask;
	}

	do {
		if (pTask == NULL) {
			CMDQ_ERR("TASK: no free task, hwid:%x", hwid);
			CMDQ_ERR("thread:%x prev:%llx next:%llx", thread,
				(u64)gCmdqFreeTask[hwid][threadID].prev,
				(u64)gCmdqFreeTask[hwid][threadID].next);
			break;
		}

		if (pTask->bufferSize <= 0) {
			CMDQ_ERR("TASK: invalid task %llx command buffer, size:%x",
				(u64)pTask, pTask->bufferSize);
			pTask = NULL;
			break;
		}

		/* init basic information */
		pTask->taskState  = TASK_STATE_WAITING;
		pTask->scenario   = scenario;
		pTask->hwid = hwid;
		pTask->thread	 = thread; /* note we dispatch thread form normal path */
		pTask->irqFlag	= 0;
		pTask->waitCookie = cookie;

		/* command buffer related */
		/* 1. map command buffer VA */
		status = cmdq_pkvm_map_task_command_buffer_VA(pTask);
		if (status < 0) {
			pTask = NULL;
			break;
		}
		/* 2. compose secure path command*/
		CMDQ_MSG("size:%x va base:%llx",
			cmdq_tz_get_cmd_block_size(pTask->thread),
			(u64)pTask->pVABase);

		CALL_FROM_OPS(memset, pTask->pVABase, 0, cmdq_tz_get_cmd_block_size(pTask->thread));

		pTask->commandSize = 0;
		pTask->pCMDEnd = pTask->pVABase - 1;

		cmdq_task_jump(pTask, CMDQ_INST_SIZE);
		cmdq_tz_assign_tzmp_command(pTask);
		cmdq_task_finalize_loop(pTask);

#if defined(CMDQ_DEBUG)
		cmdqUtilPrintHexDump("[CMDQ][pkvm]", pTask->pVABase, pTask->commandSize,
			pTask->MVABase);
#endif
		if (is_mdp_thread(hwid, thread))
			pTask->taskState = TASK_STATE_MDP_RDY;

		if (pTask->taskState != TASK_STATE_MDP_RDY)
			/* remove task form free list*/
			list_delete(&(pTask->listEntry));
	} while (0);//test

	if (pTask) {
		if (is_mdp_thread(hwid, thread))
			CMDQ_MSG("<--TASK: acquire, pTask:0x%llx task_state:%x", (u64)pTask, pTask->taskState);
		else
			CMDQ_MSG("<--TASK: acquire, pTask:0x%llx", (u64)pTask);
	}

	return pTask;
}


struct ThreadStruct *cmdq_tz_get_thread_struct_by_id(const uint32_t thread)
{
#undef FUNC
#define FUNC "[cmdq_tz_get_thread_struct_by_id]"
	if (thread >= CMDQ_MAX_THREAD_COUNT) {
		CMDQ_ERR("thread:%x get failed", thread);
		return NULL;
	}

	/* support one thread in secure world now
	 * the thread id is dispatched from normal world, and secure context
	 */
	struct ThreadStruct *pThread = &(gCmdqContext.thread[thread]);
	return pThread;
}

int32_t cmdq_pkvm_reset_HW_thread(struct TaskStruct *pTask)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_reset_HW_thread]"
	uint32_t base, thread, loop = 0;

	if (!pTask) {
		CMDQ_ERR("ptask is null");
		return -(CMDQ_ERR_BAD_PARAM);
	}

	if (!cmdq_tz_is_a_secure_thread(pTask->thread)) {
		CMDQ_ERR("Thread is invalid thrd:%x", pTask->thread);
		return -(CMDQ_ERR_BAD_PARAM);
	}

	base = cmdq_get_base_by_hwid(pTask->hwid);


	thread = pTask->thread;
#if defined(CMDQ_DEBUG)
	CMDQ_MSG("EXEC: reset HW thread:%x", thread);
#endif
	if (!base) {
		CMDQ_ERR("base is null");
		return -(CMDQ_ERR_FAULT);
	}

	CMDQ_REG_SET32(base, CMDQ_THR_WARM_RESET(base, thread), 0x01);

	while (CMDQ_REG_GET32(base, CMDQ_THR_WARM_RESET(base, thread)) == 0x1) {
		if (loop > CMDQ_MAX_LOOP_COUNT) {
			CMDQ_ERR("thread:%x failed loop:%x", thread, loop);

			return -(CMDQ_ERR_RESET_HW_FAILED);
		}
		loop++;
	}

#if defined(CMDQ_DEBUG)
	/* reset THR_EXEC_COUNT in shared DRAM */
	CMDQ_MSG("EXEC: reset HW thread%x + , CNT:%x",
		thread, CMDQ_REG_GET32(base, CMDQ_THR_EXEC_CNT(base, thread)));
#endif

	CMDQ_REG_SET32(base, CMDQ_THR_EXEC_CNT(base, thread), 0);

#if defined(CMDQ_DEBUG)
	CMDQ_MSG("- , CNT:%x", CMDQ_REG_GET32(base, CMDQ_THR_EXEC_CNT(base, thread)));
#endif

	return 0;
}

static enum CMDQ_HW_THREAD_PRIORITY_ENUM cmdq_tz_priority_from_scenario(enum CMDQ_SCENARIO_ENUM scenario)
{
	switch (scenario) {
	case CMDQ_SCENARIO_PRIMARY_DISP:
	case CMDQ_SCENARIO_PRIMARY_ALL:
	case CMDQ_SCENARIO_SUB_MEMOUT:
	case CMDQ_SCENARIO_SUB_DISP:
	case CMDQ_SCENARIO_SUB_ALL:
	case CMDQ_SCENARIO_RDMA1_DISP:
	case CMDQ_SCENARIO_RDMA2_DISP:
	case CMDQ_SCENARIO_MHL_DISP:
	case CMDQ_SCENARIO_RDMA0_DISP:
	case CMDQ_SCENARIO_RDMA0_COLOR0_DISP:
	case CMDQ_SCENARIO_DISP_MIRROR_MODE:
	case CMDQ_SCENARIO_PRIMARY_MEMOUT:
	case CMDQ_SCENARIO_DISP_CONFIG_AAL:
	case CMDQ_SCENARIO_DISP_CONFIG_PRIMARY_GAMMA:
	case CMDQ_SCENARIO_DISP_CONFIG_SUB_GAMMA:
	case CMDQ_SCENARIO_DISP_CONFIG_PRIMARY_DITHER:
	case CMDQ_SCENARIO_DISP_CONFIG_SUB_DITHER:
	case CMDQ_SCENARIO_DISP_CONFIG_PRIMARY_PWM:
	case CMDQ_SCENARIO_DISP_CONFIG_SUB_PWM:
	case CMDQ_SCENARIO_DISP_CONFIG_PRIMARY_PQ:
	case CMDQ_SCENARIO_DISP_CONFIG_SUB_PQ:
	case CMDQ_SCENARIO_DISP_CONFIG_OD:
		/* color path */
	case CMDQ_SCENARIO_DISP_COLOR:
	case CMDQ_SCENARIO_USER_DISP_COLOR:
		/* secure path */
	case CMDQ_SCENARIO_DISP_PRIMARY_DISABLE_SECURE_PATH:
	case CMDQ_SCENARIO_DISP_SUB_DISABLE_SECURE_PATH:
		/* currently, a prefetch thread is always in high priority. */
		return CMDQ_THR_PRIO_DISPLAY_CONFIG;

		/* HACK: force debug into 0/1 thread */
	case CMDQ_SCENARIO_DEBUG_PREFETCH:
		return CMDQ_THR_PRIO_DISPLAY_CONFIG;

	case CMDQ_SCENARIO_DISP_ESD_CHECK:
	case CMDQ_SCENARIO_DISP_SCREEN_CAPTURE:
		return CMDQ_THR_PRIO_DISPLAY_ESD;

	case CMDQ_SCENARIO_HIGHP_TRIGGER_LOOP:
		return CMDQ_THR_PRIO_SUPERHIGH;

	case CMDQ_SCENARIO_LOWP_TRIGGER_LOOP:
		return CMDQ_THR_PRIO_SUPERLOW;

	default:
		/* other cases need exta logic, see below. */
		break;
	}

	if (scenario == CMDQ_SCENARIO_TRIGGER_LOOP)
		return CMDQ_THR_PRIO_DISPLAY_TRIGGER;
	else
		return CMDQ_THR_PRIO_NORMAL;
}

int32_t cmdq_pkvm_insert_task_from_thread_array_by_cookie(struct TaskStruct *pTask,
	struct ThreadStruct *pThread, const uint32_t cookie, const bool resetHWThread)
{
#undef FUNC
#define FUNC "[insert_task_from_thread_array_by_cookie]"
	uint32_t max_task = 0;

	if (NULL == pTask || NULL == pThread) {
		CMDQ_ERR("pTask:%llx pThread:%llx", (u64)pTask, (u64)pThread);
		CMDQ_ERR("cookie:%x needReset:%u", cookie, (unsigned int)resetHWThread);
		return -(CMDQ_ERR_NULL_TASK);
	}

	CMDQ_MSG("EXEC: insert to thread:%d", pTask->thread);

	if (resetHWThread) {
		pThread->waitCookie = cookie;
		pThread->nextCookie = cookie + 1;
		if (pThread->nextCookie > CMDQ_MAX_COOKIE_VALUE - 1) {
			/* Reach the maximum cookie */
			pThread->nextCookie = 0;
		}

		/* taskCount must start from 0. */
		/* and we are the first task, so set to 1. */
		pThread->taskCount = 1;

	} else {
		pThread->nextCookie += 1;
		if (pThread->nextCookie > CMDQ_MAX_COOKIE_VALUE - 1) {
			/* Reach the maximum cookie */
			pThread->nextCookie = 0;
		}

		pThread->taskCount++;
	}

	max_task = cmdq_tz_get_max_task_in_thread(pTask->thread);
	if (max_task != 0)
		pThread->pCurTask[cookie % max_task] = pTask;

	CMDQ_MSG("done");
	return 0;
}

static int32_t cmdq_pkvm_enable_HW_thread(struct TaskStruct *pTask)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_enable_HW_thread]"
	uint32_t base, thread;

	if (!pTask) {
		CMDQ_ERR("ptask is null");
		return -(CMDQ_ERR_BAD_PARAM);
	}

	base = cmdq_get_base_by_hwid(pTask->hwid);

	if (!base) {
		CMDQ_ERR("base is null");
		return -(CMDQ_ERR_FAULT);
	}

	if (!cmdq_tz_is_a_secure_thread(pTask->thread)) {
		CMDQ_ERR("invalid thread value");
		return -(CMDQ_ERR_BAD_PARAM);
	}
	thread = (uint32_t)pTask->thread;

	CMDQ_REG_SET32(base, CMDQ_THR_ENABLE_TASK(base, thread), 0x01);

	CMDQ_MSG("EXEC: enable thread:%x val:%x", thread,
		CMDQ_REG_GET32(base, CMDQ_THR_ENABLE_TASK(base, thread)));

	return 0;
}

int32_t cmdq_pkvm_exec_task_async(struct TaskStruct *pTask, uint32_t hwid_thrd)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_exec_task_async]"
	struct ThreadStruct *pThread;
	int32_t status = 0;
	uint32_t threadPrio, base, thread, cookie;

	if (!pTask) {
		CMDQ_ERR("ptask is null");
		return -(CMDQ_ERR_BAD_PARAM);
	}
	CMDQ_ERR("ptask thread:%d hwid:%x", pTask->thread, pTask->hwid);
	base = cmdq_get_base_by_hwid(pTask->hwid);
	if (!base) {
		CMDQ_ERR("base is null");
		return -(CMDQ_ERR_FAULT);
	}
	CMDQ_ERR("ptask base:%llx", (u64)base);
	cookie = pTask->waitCookie;


	thread = CMDQ_GET_THREAD(hwid_thrd);

	CMDQ_MSG("-->EXEC: task:%llx thread:%x va:%llx pa:%llx",
		(u64)pTask, thread, (u64)pTask->pVABase, (u64)pTask->MVABase);
	CMDQ_MSG("size:%x bufferSize:%x scenario:%x",
		pTask->commandSize, pTask->bufferSize, pTask->scenario);
	CMDQ_MSG("cookie:%x thread:%x spr0:%x spr1:%x",
		cookie, thread,
		CMDQ_REG_GET32(base, CMDQ_THR_SPR0(base, thread)),
		CMDQ_REG_GET32(base, CMDQ_THR_SPR1(base, thread)));
	CMDQ_MSG("spr2:%x spr3:%x",
		CMDQ_REG_GET32(base, CMDQ_THR_SPR2(base, thread)),
		CMDQ_REG_GET32(base, CMDQ_THR_SPR3(base, thread)));

	pThread = cmdq_tz_get_thread_struct_by_id(thread);
	if (!pThread) {
		CMDQ_ERR("can't get thread struct by id:%x", thread);
		return -(CMDQ_ERR_INVALID_SECURITY_THREAD);
	}

	/* attach task to thread, so switch state to BUSY */
	pTask->taskState = TASK_STATE_BUSY;

	status = cmdq_pkvm_reset_HW_thread(pTask);
	if (status < 0)
		return status;

	CMDQ_MSG("EXEC: new HW thread:%x", thread);

	/* NWd CMDQ will monitor task execute result, so we enable EXEC_CMD only */
	CMDQ_REG_SET32(base, CMDQ_THR_IRQ_ENABLE(base, thread),
		CMDQ_THR_IRQ_FALG_EXEC_CMD | CMDQ_THR_IRQ_FALG_INVALID_INSTN);

	/* HW thread config */
	/* HACK: disable HW timeout */
	CMDQ_REG_SET32(base, CMDQ_THR_INST_CYCLES(base, thread), 0);
	/* set THRx_SECURITY=1, THRx_SECURE_IRQ_EN=0 */
	CMDQ_REG_SET32(base, CMDQ_THR_SECURITY(base, thread), 0x1);
	CMDQ_MSG("SECURITY:%x", CMDQ_REG_GET32(base, CMDQ_THR_SECURITY(base, thread)));
	CMDQ_REG_SET32(base, CMDQ_THR_END_ADDR(base, thread),
		CMDQ_PKVM_REG_SHIFT_ADDR(pTask->MVABase + pTask->commandSize));
	CMDQ_REG_SET32(base, CMDQ_THR_CURR_ADDR(base, thread),
		CMDQ_PKVM_REG_SHIFT_ADDR(pTask->MVABase));

	/* thread priority */
	if (pTask->scenario >= CMDQ_MAX_SCENARIO_COUNT) {
		CMDQ_ERR("invalid scenario:%u", pTask->scenario);
		return -(CMDQ_ERR_BAD_PARAM);
	}
	threadPrio = cmdq_tz_priority_from_scenario((enum CMDQ_SCENARIO_ENUM)pTask->scenario);
	/* bit 0-2 for priority level; */
	CMDQ_REG_SET32(base, CMDQ_THR_CFG(base, thread), threadPrio & 0x7);	/* bit 0-2 for priority level; */

	CMDQ_MSG("pc:%llx qos:%x", pTask->MVABase, threadPrio);

	/* attach pTask to the thread */
	cmdq_pkvm_insert_task_from_thread_array_by_cookie(pTask, pThread, (uint32_t)cookie, true);

	/* enable HW */
	cmdq_pkvm_enable_HW_thread(pTask);

	return status;
}

void *memset(void *dst, int c, size_t count)
{
	return CALL_FROM_OPS(memset, dst, c, count);
}

static int32_t cmdq_drv_isp_setup_task(uint32_t metaex_type,
	struct iwcCmdqMessageEx_t *msgex,
	struct iwcCmdqMessageEx2_t *msgex2,
	struct isp_exec_metadata *isp_execmeta,
	struct iwcCmdqSecStatus_t *secStatus)
{
#undef FUNC
#define FUNC "[cmdq_drv_isp_setup_task]"
	/* TODO: Check with User */
	CMDQ_MSG("metaex_type:%x", metaex_type);

	if (metaex_type == CMDQ_METAEX_FD_IOVA)
		return cmdq_drv_isp_setup_iova(msgex ? msgex->data : NULL,
			msgex ? msgex->size : 0, isp_execmeta, secStatus);

	if (metaex_type == CMDQ_METAEX_FD || metaex_type == CMDQ_METAEX_FD_NO_SUBMIT)
		return cmdq_drv_isp_setup_task_fd(msgex ? msgex->data : NULL,
			msgex ? msgex->size : 0, isp_execmeta, secStatus);

	if (metaex_type == CMDQ_METAEX_CQ)
		return cmdq_drv_isp_setup_task_cq(
			msgex ? &msgex->isp : NULL,
			&msgex2->isp,
			isp_execmeta ? &isp_execmeta->cq : NULL, secStatus);

	return 0;
}


int32_t cmdq_pkvm_handle_submit_task_async(
	uint32_t hwid_thrd,
	uint32_t waitCookie,
	uint32_t scenario,
	struct iwcCmdqMessage_t *pIwcMessage,
	struct iwcCmdqMessageEx_t *msgex,
	struct iwcCmdqMessageEx2_t *msgex2
)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_handle_submit_task_async]"
	struct TaskStruct *pTask = NULL;
	int32_t status = 0;
	struct DrIPCData_t ipcData; /* IPC buffer*/
	struct tlApiCmdqExecMetadata_t *pMetadata;

	CALL_FROM_OPS(memset, &ipcData, 0, sizeof(struct DrIPCData_t));

	if (pIwcMessage && msgex && msgex2) {

		/* fill IPC message */
		ipcData.pIwcCmdqMessage = pIwcMessage;
		ipcData.message_ex = msgex;
		ipcData.message_ex2 = msgex2;

		ipcData.execMetadata.pSecFdCount = pIwcMessage->command.metadata.addrListLength;
		ipcData.execMetadata.SecIdTblLength = 0;

		pMetadata = &ipcData.execMetadata;
		cmdq_drv_isp_setup_task(
			pIwcMessage->metaex_type,
			msgex, msgex2, &pMetadata->isp_execmeta, &pIwcMessage->secStatus);
		if (pIwcMessage->metaex_type == CMDQ_METAEX_FD_NO_SUBMIT) {
			CMDQ_ERR("CMDQ_METAEX_FD_NO_SUBMIT Done");
			return 0;
		}
	}

	// compose tzmp task
	pTask = cmdq_pkvm_acquire_task_with_metadata(hwid_thrd, waitCookie, scenario);

	if (pTask == NULL)
		return -CMDQ_ERR_NULL_TASK;
	CMDQ_ERR("ptask thread:%d hwid:%x", pTask->thread, pTask->hwid);

	// submit to GCE
	status = cmdq_pkvm_exec_task_async(pTask, hwid_thrd);
	if (status < 0) {
		CMDQ_ERR("Exec task async fail status:%x", status);
	}
	return status;
}

void cmdq_hyp_submit_task(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_submit_task]"
	uint32_t hwid_thrd, waitCookie, scenario;
	int32_t status = 0;
	uint8_t hwid;

	CMDQ_MSG("enter");

	hwid_thrd = regs->regs[1] & 0xFFFFFFFF;
	waitCookie = regs->regs[2] & 0xFFFFFFFF;
	scenario = regs->regs[3] & 0x7FFF;

	hwid = (uint8_t)CMDQ_GET_HWID(hwid_thrd);
	status = cmdq_pkvm_handle_submit_task_async(
		hwid_thrd, waitCookie, scenario, NULL, NULL, NULL);

	if (status == 0)
		regs->regs[0] = SMCCC_RET_SUCCESS;
	else
		regs->regs[0] = status;
}

void cmdq_hyp_res_release(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_res_release]"
	CMDQ_MSG("enter");

	regs->regs[0] = SMCCC_RET_SUCCESS;
}

int32_t cmdq_pkvm_suspend_HW_thread(struct TaskStruct *pTask)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_suspend_HW_thread]"
	int retry = 0;
	uint32_t base, thread;

	if (!pTask) {
		CMDQ_ERR("ptask is null");
		return -(CMDQ_ERR_BAD_PARAM);
	}

	base = cmdq_get_base_by_hwid(pTask->hwid);
	if (!base)
		return -(CMDQ_ERR_BAD_PARAM);
	thread = pTask->thread;

	if (thread >= CMDQ_MAX_THREAD_COUNT) {
		CMDQ_ERR("invalid thread(%d)", thread);
		return -(CMDQ_ERR_FAULT);
	}

	CMDQ_REG_SET32(base, CMDQ_THR_SUSPEND_TASK(base, thread), 0x01);

	while (!(CMDQ_REG_GET32(base, CMDQ_THR_CURR_STATUS(base, thread)) & 0x2)) {
		if (retry >= 100) {
			CMDQ_ERR("retry:%x idx:%x", retry, thread);
			break;
		}
		++retry;
	}

	return 0;
}

int32_t *cmdq_tz_get_pc(const struct TaskStruct *pTask, uint32_t thread,
	uint32_t insts[4])
{
#undef FUNC
#define FUNC "[cmdq_tz_get_pc]"
	u64 currPC = 0LL;
	uint8_t *pInst = NULL;
	uint32_t base;

	if (!pTask) {
		CMDQ_ERR("ptask is null");
		return NULL;
	}

	base = cmdq_get_base_by_hwid(pTask->hwid);
	if (!base) {
		CMDQ_ERR("base is null");
		return NULL;
	}

	if (thread >= CMDQ_MAX_THREAD_COUNT) {
		CMDQ_ERR("invalid thread id");
		return NULL;
	}

	insts[0] = 0;
	insts[1] = 0;
	insts[2] = 0;
	insts[3] = 0;

	currPC = CMDQ_PKVM_REG_REVERT_ADDR(CMDQ_REG_GET32(base, CMDQ_THR_CURR_ADDR(base, thread)));
	pInst = (uint8_t *) pTask->pVABase + (currPC - pTask->MVABase);

	CMDQ_ERR("[PC] hwid:%x thr:%x PC:%llx", pTask->hwid, thread, (u64)currPC);
	CMDQ_ERR("pVABase:%llx MVABase:%llx", (u64)pTask->pVABase, (u64)pTask->MVABase);

	if (((uint8_t *) pTask->pVABase <= pInst) && (pInst <= (uint8_t *) pTask->pCMDEnd)) {
		if (pInst != (uint8_t *)pTask->pCMDEnd + 4) {
			/* If PC points to start of pCMD, */
			/* - 8 causes access violation */
			insts[2] = *(uint32_t *)(pInst + 0);
			insts[3] = *(uint32_t *)(pInst + 4);
		} else {
			insts[2] = *(uint32_t *)(pInst - 8);
			insts[3] = *(uint32_t *)(pInst - 4);
		}
	} else {
		/* invalid PC address */
		return NULL;
	}

	return (uint32_t *) pInst;
}

void cmdq_tz_dump_pc(const struct TaskStruct *pTask, uint32_t thread, const char *tag)
{
#undef FUNC
#define FUNC "[cmdq_tz_dump_pc]"
	uint32_t *pcVA = NULL;
	uint32_t insts[4] = { 0 };

	pcVA = cmdq_tz_get_pc(pTask, thread, insts);
	if (pcVA) {
		CMDQ_ERR("hwid:%x thread:%x PC(VA):%llx", pTask->hwid, thread, (u64)pcVA);
		CMDQ_ERR("inst2:%x inst3:%x", insts[2], insts[3]);
	} else {
		CMDQ_ERR("hwid:%x thread:%x PC(VA): Not available", pTask->hwid, thread);
	}

}

int32_t cmdq_pkvm_attach_error_task(const struct TaskStruct *pTask, uint32_t thread)
{
#undef FUNC
#define FUNC "[attach_error_task]"
	struct ThreadStruct *pThread = NULL;
	uint32_t base;

	if (!pTask) {
		CMDQ_ERR("ptask is null");
		return -(CMDQ_ERR_BAD_PARAM);
	}

	base = cmdq_get_base_by_hwid(pTask->hwid);
	if (!base) {
		CMDQ_ERR("base is null");
		return -(CMDQ_ERR_FAULT);
	}


	if (thread >= CMDQ_MAX_THREAD_COUNT) {
		CMDQ_ERR("Invalid thread:%x", thread);
		return -(CMDQ_ERR_BAD_PARAM);
	}

	pThread = cmdq_pkvm_get_thread_struct_by_id(thread);
	if (!pThread)
		return -(CMDQ_ERR_BAD_PARAM);
	if (pTask->throwAEE) {
		uint64_t curr_addr, end_addr;
		uint32_t value[8] = { 0 };

		CMDQ_ERR("Begin of Error errNum:%llx", (u64)gCmdqContext.errNum);
		CMDQ_ERR("Error Thread(%llx) Status", (u64)thread);

		curr_addr = CMDQ_PKVM_REG_REVERT_ADDR(CMDQ_REG_GET32(base, CMDQ_THR_CURR_ADDR(base, thread)));
		end_addr = CMDQ_PKVM_REG_REVERT_ADDR(CMDQ_REG_GET32(base, CMDQ_THR_END_ADDR(base, thread)));
		value[0] = CMDQ_REG_GET32(base, CMDQ_THR_WAIT_TOKEN(base, thread));
		value[1] = CMDQ_REG_GET32(base, CMDQ_THR_EXEC_CNT(base, thread));
		value[2] = CMDQ_REG_GET32(base, CMDQ_THR_IRQ_STATUS(base, thread));
		value[3] = CMDQ_REG_GET32(base, CMDQ_THR_INST_CYCLES(base, thread));
		value[4] = CMDQ_REG_GET32(base, CMDQ_THR_CURR_STATUS(base, thread));
		value[5] = CMDQ_REG_GET32(base, CMDQ_THR_IRQ_ENABLE(base, thread));
		value[6] = CMDQ_REG_GET32(base, CMDQ_THR_ENABLE_TASK(base, thread));
		value[7] = CMDQ_REG_GET32(base, CMDQ_THR_SECURITY(base, thread));

		CMDQ_ERR("Enabled:%x IRQ:%x Thread PC:%llx End:%llx",
			 value[6], value[2], curr_addr, end_addr);
		CMDQ_ERR("Wait Token:%x Curr Cookie:%x", value[0], value[1]);

		CMDQ_ERR("Wait Cookie:%llx Next Cookie:%llx Task Cnt:%llx",
			 (u64)pThread->waitCookie,
			 (u64)pThread->nextCookie, (u64)pThread->taskCount);

		CMDQ_ERR("Timeout Cycle:%x Status:%x", value[3], value[4]);

		CMDQ_ERR("IRQ_EN:%x Secure:%x", value[5], value[7]);

		CMDQ_ERR("spr %x %x %x %x",
			 CMDQ_REG_GET32(base, CMDQ_THR_SPR0(base, thread)),
			 CMDQ_REG_GET32(base, CMDQ_THR_SPR1(base, thread)),
			 CMDQ_REG_GET32(base, CMDQ_THR_SPR2(base, thread)),
			 CMDQ_REG_GET32(base, CMDQ_THR_SPR3(base, thread)));

		CMDQ_ERR("Error Thread(%x) PC", thread);
		cmdq_tz_dump_pc(pTask, thread, "ERR");

		CMDQ_ERR("Error Task(%llx) Status", (u64)pTask);

		CMDQ_ERR("Task:%llx Scenario:%d State:%d", (u64)pTask, pTask->scenario, pTask->taskState);
		CMDQ_ERR("Priority:%d VABase:%llx", pTask->priority, (u64)pTask->pVABase);

		CMDQ_ERR("Error Command(%llx) Buffer", (u64)pTask);
		cmdqUtilPrintHexDump("[CMDQ][tz]", pTask->pVABase,
			pTask->commandSize, pTask->MVABase);

		CMDQ_ERR("End of Error errNum:%d", gCmdqContext.errNum);
	}
	if (gCmdqContext.errNum != 0xFFFFFFFFU)
		gCmdqContext.errNum++;
	return 0;
}

void cmdq_pkvm_remove_all_task_in_thread_unlocked(uint32_t thread)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_remove_all_task_in_thread_unlocked]"
	struct ThreadStruct *pThread = NULL;
	struct TaskStruct *pTask   = NULL;
	uint32_t index = 0;

	if (thread < CMDQ_MIN_SECURE_THREAD_ID ||
		thread >= CMDQ_MAX_SECURE_THREAD_COUNT + CMDQ_MIN_SECURE_THREAD_ID) {
		CMDQ_ERR("Invalid thread:%llx", (u64)thread);
		return;
	}

	do {
		pThread = cmdq_pkvm_get_thread_struct_by_id(thread);
		if (!pThread)
			return;

		for (index = 0; index < cmdq_tz_get_max_task_in_thread(thread); ++index) {

			pTask = pThread->pCurTask[index];
			if (pTask == NULL)
				continue;
			if (pTask->throwAEE) {
				CMDQ_ERR("RELEASE_ALL_TASK: release task %llx", (u64)pTask);
			}
			pTask->irqFlag = 0xDEADDEAD; // unknown state;

			cmdqPkvmRemoveTaskByCookieAndRelease(
				pTask, thread, (uint32_t)index, TASK_STATE_ERROR);
		}
		pThread->taskCount = 0;
		pThread->waitCookie = pThread->nextCookie;
	} while (0);
}

int32_t cmdq_pkvm_disable_HW_thread(struct TaskStruct *pTask)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_disable_HW_thread]"
	uint32_t base, thread;

	if (!pTask) {
		CMDQ_ERR("ptask is null");
		return -(CMDQ_ERR_BAD_PARAM);
	}

	base = cmdq_get_base_by_hwid(pTask->hwid);

	if (pTask->thread == CMDQ_INVALID_THREAD) {
		CMDQ_ERR("invalid thread value");
		return -(CMDQ_ERR_BAD_PARAM);
	}
	thread = pTask->thread;

	if (!base) {
		CMDQ_ERR("base is null");
		return -(CMDQ_ERR_FAULT);
	}

	cmdq_pkvm_reset_HW_thread(pTask);
#if defined(CMDQ_DEBUG)
	CMDQ_MSG("EXEC: disable HW thread:%llx", (u64)thread);
#endif
	CMDQ_REG_SET32(base, CMDQ_THR_ENABLE_TASK(base, thread), 0x00);
	return 0;
}

int cmdq_pkvm_get_and_update_CNT_to_shared_CNT_region(struct TaskStruct *pTask,
	uint32_t *cookie_out)
{
#undef FUNC
#define FUNC "[cmdq_pkvm_get_and_update_CNT_to_shared_CNT_region]"
	uint32_t base, thread;
	uint32_t cookie;

	if (!pTask || !cookie_out) {
		CMDQ_ERR("ptask or cookie_out is null");
		return -EINVAL;
	}

	base = cmdq_get_base_by_hwid(pTask->hwid);
	thread = pTask->thread;

	if (!base) {
		CMDQ_ERR("base is null");
		return -EFAULT;
	}

	cookie = CMDQ_GET_COOKIE_CNT(base, thread);

	CMDQ_REG_SET32(base, CMDQ_THR_EXEC_CNT(base, thread), (uint32_t)cookie);

#if defined(CMDQ_DEBUG)
	CMDQ_MSG("SHARED_CNT: update thread:%llx", (u64)thread);
	CMDQ_MSG("shared_cookie:%llx", (u64)cookie);
#endif
	*cookie_out = cookie;
	return 0;
}

void cmdq_hyp_cancel_task(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_cancel_task]"
	uint32_t hwid_thrd, scenario_aee, base = 0, max_task = 0;
	int32_t hwid, thread;
	int ret;
	uint32_t cookie, currCookie;
	struct ThreadStruct *pThread = NULL;
	struct TaskStruct  *pTask = NULL;
	bool throwAEE;

	CMDQ_MSG("enter");

	hwid_thrd = regs->regs[1] & 0xFFFFFFFF;
	cookie = regs->regs[2] & 0xFFFFFFFF;
	scenario_aee = regs->regs[3] & 0xFFFFFFFF;
	throwAEE = (scenario_aee & (1U << 16)) != 0;
	CMDQ_ERR("hwid_thrd:0x%x cookie:0x%x scenario_aee:%x throwAEE:%x",
			hwid_thrd, cookie, scenario_aee, throwAEE);
	thread = CMDQ_GET_THREAD(hwid_thrd);
	hwid = CMDQ_GET_HWID(hwid_thrd);

	do {
		pThread = cmdq_pkvm_get_thread_struct_by_id(thread);
		if (!pThread) {
			CMDQ_ERR("pthead is null");
			return;
		}
		max_task = cmdq_tz_get_max_task_in_thread(thread);

		if (max_task == 0) {
			CMDQ_ERR("max_task is 0");
			return;
		}

		pTask = pThread->pCurTask[cookie % max_task];
		if (pTask == NULL) {
			CMDQ_ERR("CANCEL_TASK: thread:%llx pCurTask:%llx is NULL task",
				(u64)thread, (u64)cookie);
			return;
		}
		pTask->thread = thread;
		pTask->hwid = hwid;
		ret = cmdq_pkvm_get_and_update_CNT_to_shared_CNT_region(pTask, &currCookie);
		if (ret) {
			CMDQ_ERR("Failed to get cookie: %d", ret);
			currCookie = 0;
		}
		cmdq_pkvm_suspend_HW_thread(pTask);

		base = cmdq_get_base_by_hwid(pTask->hwid);
		if (!base) {
			CMDQ_ERR("base is null");
			return;
		}

		pTask->throwAEE = throwAEE;

		CMDQ_ERR("CANCEL_TASK: start to remove all tasks on thread %llx", (u64)thread);

		if (pTask->throwAEE) {
			CMDQ_ERR("since error task(cookie:%lx), currCookie:%lx",
				cookie, currCookie);
		}

#if defined(CMDQ_DEBUG)
		cmdqUtilPrintHexDump("[CMDQ][pkvm]", pTask->pVABase, pTask->commandSize,
			pTask->MVABase);
#endif
		/* dump error */
		if (throwAEE)
			cmdq_pkvm_attach_error_task(pTask, thread);

		/* call user cb */
		cmdq_task_cb(pTask);

		/* remove all task in thread */
		cmdq_pkvm_remove_all_task_in_thread_unlocked(thread);
	} while (0);
	pTask->thread = thread;
	pTask->hwid = hwid;
	if (pTask->throwAEE) {
		CMDQ_ERR("CANCEL_TASK: clear thread %llx shared_cookie to 0", (u64)thread);
	}

	if (!base) {
		CMDQ_ERR("base is null");
		return;
	}

	CMDQ_REG_SET32(base, CMDQ_THR_EXEC_CNT(base, thread), 0);

	cmdq_pkvm_disable_HW_thread(pTask);

	regs->regs[0] = SMCCC_RET_SUCCESS;
	return;
}

void cmdq_hyp_path_res_allocate(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_path_res_allocate]"
	CMDQ_MSG("enter");

	cmdq_pkvm_cmd_buffer_init();
	cmdq_pkvm_acquire_task_with_metadata((MDP_HWID<<5 | MDP_THR_IDX), 0x1, CMDQ_MAX_SCENARIO_COUNT);
	regs->regs[0] = SMCCC_RET_SUCCESS;
}

void cmdq_hyp_path_res_release(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_path_res_release]"
	CMDQ_MSG("enter");

	regs->regs[0] = SMCCC_RET_SUCCESS;
}

void cmdq_hyp_pkvm_init(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_pkvm_init]"
	struct TaskStruct *pTask;
	int32_t index, i, j, core;

	CMDQ_MSG("enter");

	/* Reset overall context */
	CALL_FROM_OPS(memset, &gCmdqContext, 0, sizeof(struct ContextStruct));

	pTask = gCmdqContext.taskInfo;
	for (core = 0, index = 0; core < CMDQ_MAX_SECURE_CORE_COUNT; core++) {
		for (i = 0; i < CMDQ_MAX_SECURE_THREAD_COUNT; i++) {
			list_initialize(&gCmdqFreeTask[core][i]);
			for (j = 0; j < cmdq_tz_get_max_task_in_thread(CMDQ_MIN_SECURE_THREAD_ID + i); j++) {
				/* Check for overflow before incrementing index */
				if (index >= CMDQ_MAX_FIXED_TASK) {
					CMDQ_ERR("Task index overflow: index=%d max=%d", index, CMDQ_MAX_FIXED_TASK);
					regs->regs[0] = (uint32_t)SMCCC_RET_NOT_SUPPORTED;
					return;
				}

				list_initialize(&(pTask[index].listEntry));
				CALL_FROM_OPS(memset, &pTask[index], 0, sizeof(struct TaskStruct));

				pTask[index].taskState = TASK_STATE_IDLE;
				/* Init CMD buffer when setup secure path resource*/
				pTask[index].pVABase = NULL;
				pTask[index].pCMDEnd = NULL;
				pTask[index].MVABase = 0; /* Delay CMD buffer init when setup path resource */
				pTask[index].hwid = core;
				pTask[index].thread = CMDQ_MIN_SECURE_THREAD_ID + i;
				// be carefully that list parameter order is not same as linux version
				// secure world's list: list_add_tail(list, list_node)
				list_add_tail_new(&gCmdqFreeTask[core][i], &(pTask[index].listEntry));
				index++;
			}
		}
	}

	CMDQ_MSG("<--init: core done");

	regs->regs[0] = SMCCC_RET_SUCCESS;
}

void cmdq_hyp_pkvm_disable(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_pkvm_disable]"
	CMDQ_MSG("enter");

	regs->regs[0] = SMCCC_RET_SUCCESS;
}

static bool share_memory_to_hyp(uint64_t region_start, uint64_t region_size)
{
#undef FUNC
#define FUNC "[share_memory_to_hyp]"
	int ret = 0;
	uint64_t share_idx, share_abort_idx, region_pfn = region_start >> PAGE_SHIFT,
	  pfn_total = region_size >> PAGE_SHIFT;
	uint64_t pfn;

	for (share_idx = 0; share_idx < pfn_total; share_idx++) {
		if (share_idx > (~(u64)0) - region_pfn) {
			CMDQ_ERR("pfn overflow in share");
			goto share_abort_handle;
		}
		pfn = region_pfn + share_idx;
		ret = pkvm_cmdq_ops->host_share_hyp(pfn);

		if (ret) {
			CMDQ_ERR("share memory fail");
			goto share_abort_handle;
		}
	}
	/* Pin those shared memory pages to hyp */
	ret = pkvm_cmdq_ops->pin_shared_mem(
		(void *)(hyp_phys_to_virt((phys_addr_t)region_start)),
		(((void *)hyp_phys_to_virt((phys_addr_t)region_start)) +
		region_size));

	if (ret) {
		CMDQ_ERR("pin memory fail, error code:%llx", ret);
		goto share_abort_handle;
	}

	return true;

share_abort_handle:
	for (share_abort_idx = 0; share_abort_idx < share_idx;
		 share_abort_idx++) {
		if (share_abort_idx > (~(u64)0) - region_pfn) {
			pkvm_cmdq_ops->puts("pfn overflow in unshare");
			break;
		}
		pfn = region_pfn + share_abort_idx;
		ret = pkvm_cmdq_ops->host_unshare_hyp(pfn);
		if (ret) {
			pkvm_cmdq_ops->puts(
				"host_unshare_hyp fail");
			break;
		}
	}
	return false;
}

void cmdq_hyp_pkvm_share(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_pkvm_share]"
	int ret = 0;

#if defined(CMDQ_DEBUG)
	CMDQ_MSG("enter %llx %llx %llx %llx",
		(u64)regs->regs[1], (u64)regs->regs[2],
		(u64)regs->regs[3], (u64)regs->regs[4]);
	CMDQ_MSG("enter %llx %llx %llx %llx",
		(u64)regs->regs[5], (u64)regs->regs[6],
		(u64)regs->regs[7], (u64)regs->regs[8]);
#endif
	ret = share_memory_to_hyp(regs->regs[1], regs->regs[2]);
	ret = share_memory_to_hyp(regs->regs[3], regs->regs[4]);
	ret = share_memory_to_hyp(regs->regs[5], regs->regs[6]);

	if (ret < 0) {
		CMDQ_MSG("share memory fail");
		regs->regs[0] = SMCCC_RET_INVALID_PARAMETER;
	} else {
		CMDQ_MSG("share memory done");
		regs->regs[0] = SMCCC_RET_SUCCESS;
	}
}

void cmdq_hyp_pkvm_iwc_submit(struct user_pt_regs *regs)
{
#if defined(CMDQ_IWC_ENABLE)
	struct iwcCmdqMessage_t *pIwcMessage = NULL;
	struct iwcCmdqMessageEx_t *msgex = NULL;
	struct iwcCmdqMessageEx2_t *msgex2 = NULL;
	int ret = 0;
	int32_t hwid_thrd;
	uint8_t hwid;

#if defined(CMDQ_DEBUG)
	CMDQ_MSG("enter regs: %llx %llx %llx %llx",
		(u64)regs->regs[1], (u64)regs->regs[2], (u64)regs->regs[3], (u64)regs->regs[4]);
	CMDQ_MSG("regs cont: %llx %llx %llx %llx",
		(u64)regs->regs[5], (u64)regs->regs[6], (u64)regs->regs[7], (u64)regs->regs[8]);
#endif

	pIwcMessage =
		(struct iwcCmdqMessage_t *)(hyp_phys_to_virt((phys_addr_t)regs->regs[1]));
	msgex =
		(struct iwcCmdqMessageEx_t *)(hyp_phys_to_virt((phys_addr_t)regs->regs[3]));
	msgex2 =
		(struct iwcCmdqMessageEx2_t *)(hyp_phys_to_virt((phys_addr_t)regs->regs[5]));

	hwid_thrd = (pIwcMessage->cmdq_id << 5) | (pIwcMessage->command.thread & 0x1F);
	CMDQ_MSG("thread %llx hwid %llx waitCookie %llx scenario %llx",
		(u64)pIwcMessage->command.thread,
		(u64)pIwcMessage->cmdq_id,
		(u64)pIwcMessage->command.waitCookie,
		(u64)pIwcMessage->command.scenario);
	CMDQ_MSG("pIwcMessage %llx msgex %llx msgex2 %llx hwid_thrd %llx",
		(u64)pIwcMessage,
		(u64)msgex,
		(u64)msgex2,
		hwid_thrd);

	hwid = (uint8_t)CMDQ_GET_HWID(hwid_thrd);

	ret = cmdq_pkvm_handle_submit_task_async(
		hwid_thrd,
		pIwcMessage->command.waitCookie,
		pIwcMessage->command.scenario,
		pIwcMessage, msgex, msgex2);

	if (ret < 0) {
		CMDQ_ERR("submit iwc fail");
		regs->regs[0] = (uint32_t)SMCCC_RET_INVALID_PARAMETER;
	} else {
		CMDQ_MSG("submit iwc done");
		regs->regs[0] = SMCCC_RET_SUCCESS;
	}
#endif
}

int cmdq_hyp_init(const struct pkvm_module_ops *ops)
{
	pkvm_cmdq_ops = ops;
	CMDQ_MSG("enter");
	cmdq_set_plat_ops(ops);
	cmdq_set_isp_ops(ops);
	cmdq_set_fdvt_ops(ops);
	return 0;
}

void cmdq_hyp_get_memory(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_get_memory]"
	uint64_t mem_base_address = regs->regs[1];
	uint64_t mem_size = regs->regs[2];
	unsigned long private_mappings_va = 0UL;
	int ret = 0;

	ret = pkvm_cmdq_ops->create_private_mapping(mem_base_address, mem_size,
				  PAGE_HYP | KVM_PGTABLE_PROT_NORMAL_NC, &private_mappings_va);
	if (!ret) {
		CMDQ_MSG("enter");

		reserved_mem_va_base = (void *)private_mappings_va;
		reserved_mem_pa_base = mem_base_address;
		CMDQ_MSG("reserved_mem_va:%llx reserved_mem_pa_base:%llx",
			(u64)reserved_mem_va_base, (u64)reserved_mem_pa_base);
	}

	ret = pkvm_cmdq_ops->host_stage2_mod_prot(mem_base_address >> PAGE_SHIFT, 0,
				  (mem_size / 2) >> PAGE_SHIFT, false);
	if (!ret) {
		CMDQ_MSG("EL1S2 unmap success");
	} else {
		CMDQ_ERR("EL1S2 unmap fail, ret:%llx", ret);
	}

	regs->regs[0] = SMCCC_RET_SUCCESS;
}

void cmdq_hyp_cam_preview_support(struct user_pt_regs *regs)
{
#undef FUNC
#define FUNC "[cmdq_hyp_cam_preview_support]"
	mtkcam_security_cam_normal_preview_support = regs->regs[1];
	CMDQ_MSG("mtkcam_security_cam_normal_preview_support:%llx",
		mtkcam_security_cam_normal_preview_support);
	regs->regs[0] = SMCCC_RET_SUCCESS;
}

uint32_t cmdq_secio_read(const uint32_t base, const uint32_t addr)
{
#undef FUNC
#define FUNC "[cmdq_secio_read]"
	uint32_t secio_type = 0;
	uint32_t val;
	uint8_t cmdq_id;

	cmdq_id = cmdq_get_hwid_by_base(base);

	/* Check for potential unsigned integer wrap in subtraction */
	if (addr < base) {
		CMDQ_ERR("addr < base, potential wrap addr:%llx base:%llx", (u64)addr, (u64)base);
		return 0;
	}

	secio_type = cmdq_secio_type(CMDQ_SECIO_TYPE_GET_OFFSET(base, addr), cmdq_id);

#ifdef CMDQ_SECIO_WA
	__SECIO_READ(secio_type,
		CMDQ_SECIO_GET_OFFSET(addr), &val);
#else
	SECIO_READ(secio_type,
		CMDQ_SECIO_GET_OFFSET(addr), &val);
#endif
	return val;
}

void cmdq_secio_write(const uint32_t base, const uint32_t addr, const uint32_t val)
{
#undef FUNC
#define FUNC "[cmdq_secio_write]"
	uint32_t secio_type = 0;
	uint8_t cmdq_id;

	cmdq_id = cmdq_get_hwid_by_base(base);

	/* Check for potential unsigned integer wrap in subtraction */
	if (addr < base) {
		CMDQ_ERR("addr < base, potential wrap addr:%llx base:%llx", (u64)addr, (u64)base);
		return;
	}

	secio_type = cmdq_secio_type(CMDQ_SECIO_TYPE_GET_OFFSET(base, addr), cmdq_id);

#ifdef CMDQ_SECIO_WA
	__SECIO_WRITE(secio_type,
		CMDQ_SECIO_GET_OFFSET(addr), val);
#else
	SECIO_WRITE(secio_type,
		CMDQ_SECIO_GET_OFFSET(addr), val);
#endif
}

MODULE_LICENSE("GPL");
