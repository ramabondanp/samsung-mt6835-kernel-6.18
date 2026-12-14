// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <asm/io.h>
#include <asm/barrier.h>
#include <asm/kvm_pkvm_module.h>

#include "smmu.h"
#include "smmu_mgmt.h"

typedef unsigned int uint32_t;
const struct pkvm_module_ops *pkvm_smmu_ops;
static uint32_t mmio_read32(void *addr)
{
	return (uint32_t)readl(addr);
}

static uint64_t mmio_read64(void *addr)
{
	return (uint64_t)readq(addr);
}

static uint32_t mmio_read32_offset(void *addr, uint32_t offset)
{
	return (uint32_t)readl((void *)(addr + offset));
}

static inline void mmio_write32(void *addr, uint32_t data)
{
	writel(data, addr);
}

static inline void mmio_write32_offset(void *addr, uint32_t offset,
				       uint32_t data)
{
	writel(data, (void *)(addr + offset));
}

void construct_cmd_sync(uint64_t *cmd)
{
	cmd[0] = COMPOSE(OP_CMD_SYNC, OP_SHIFT, OP_MASK);
	cmd[0] = cmd[0] | COMPOSE(CSIGNAL_NONE, CSIGNAL_SHIFT, CSIGNAL_MASK);
	cmd[1] = 0;
}

void construct_cmd_tlbi_s12_vmall(uint64_t *cmd, unsigned int vmid)
{
	cmd[0] = COMPOSE(CMDQ_OP_TLBI_S12_VMALL, OP_SHIFT, OP_MASK);
	cmd[0] |= COMPOSE((unsigned long)vmid, CMD_VMID_SHIFT, 0xffff);
	cmd[1] = 0;
}

void write_ste(unsigned long long *st_entry, const unsigned long long *data)
{
	int i;

	/*
	 * Mark the stream table entry as invalid to avoid race condition
	 * STE.V = 0 (bit 0) of first double word
	 */
	st_entry[0] = 0;

	/*
	 * Write to memory from upper double word of Stream Table entry such
	 * that the bottom double word which has the STE.Valid bit is written
	 * last.
	 */
	for (i = STE_SIZE_DW - 1U; i >= 0; i--)
		st_entry[i] = data[i];
	smmu_flush_dcache(st_entry, STE_SIZE);

	/* Ensure written data(STE) is observable to SMMU by performing DSB */
	dsb(sy);
}

static void push_entry_to_cmdq(uint64_t *cmdq_entry, const uint64_t *cmd_dword)
{
	if (!cmdq_entry) {
		PKVM_SMMU_MOD_PUTS("SMMUv3: error cmdq_entry ptr");
		WARN_ON(1);
		return;
	}
	for (unsigned int i = 0; i < CMD_SIZE_DW; i++)
		cmdq_entry[i] = cmd_dword[i];

	smmu_flush_dcache(cmdq_entry, CMD_SIZE);
	/*
	 * Ensure written data(command) is observable to SMMU by performing DSB
	 */
	dsb(sy);
}

/* replace error cmd with sync cmd */
static void cmdq_error_cmd_handler(smmu_device_t *dev)
{
	struct smmuv3_driver *smmuv3 = dev->smmuv3;
	uint64_t index_mask;
	uint64_t cons_reg;
	void *cmd_target;
	uint64_t cmd_sync[CMD_SIZE_DW];
	uint64_t cons_idx, cons_offset;

	if (smmuv3->prop.cmdq_entries_log2 > 63) {
		PKVM_SMMU_MOD_PUTS("cmdq_entries_log2 overflow:",
				   smmuv3->prop.cmdq_entries_log2);
		return;
	}
	index_mask = ALL_1s(smmuv3->prop.cmdq_entries_log2);
	/* find erroneous cmd's index */
	cons_reg = mmio_read32(smmuv3->cmd_queue.cons_reg_base);
	cons_idx = cons_reg & index_mask;
	cons_offset = cons_idx * CMD_SIZE;
	if (cons_offset < UINT_MAX) {
		cmd_target = (void *)((uint8_t *)smmuv3->cmd_queue.q_base +
				      cons_offset);
		/* replace erroneous cmd with sync cmd */
		construct_cmd_sync(cmd_sync);
		push_entry_to_cmdq(cmd_target, cmd_sync);
	} else
		PKVM_SMMU_MOD_PUTS("error cmd_target cons_idx=", cons_offset);
}

/*
 * check cmdq has error or not. if cmdq has error situation, fix error and adjust
 * GERRORN reg.
 */
static void smmuv3_show_cmdq_err(smmu_device_t *dev)
{
	uint32_t cons_reg;
	uint32_t gerror_reg;
	uint32_t gerror_n_reg;
	uint32_t offset;
	uint32_t offset_n;
	struct smmuv3_driver *smmuv3 = dev->smmuv3;

	offset = GERROR;
	offset_n = GERRORN;
	/* Check if global error conditions exist */
	gerror_reg = mmio_read32_offset(smmuv3->base_addr, offset);
	gerror_n_reg = mmio_read32_offset(smmuv3->base_addr, offset_n);
	/* check if the bits differ between (S)_GERROR and (S)_GERRORN */
	if ((gerror_reg & SFM_ERR_MASK) != (gerror_n_reg & SFM_ERR_MASK))
		PKVM_SMMU_MOD_PUTS("Entered service failure mode");

	if ((gerror_reg & CMDQ_ERR_MASK) == (gerror_n_reg & CMDQ_ERR_MASK))
		return;

	cons_reg = mmio_read32(smmuv3->cmd_queue.cons_reg_base);

	switch (EXTRACT(cons_reg, CMDQ_ERRORCODE_SHIFT, CMDQ_ERRORCODE_MASK)) {
	case CERROR_NONE:
		break;
	case CERROR_ILL:
		print_host_some_cmds(dev);
		cmdq_error_cmd_handler(dev);
		PKVM_SMMU_MOD_PUTS("CMDQ encountered error: CERROR_ILL");
		break;
	case CERROR_ABT:
		print_host_some_cmds(dev);
		PKVM_SMMU_MOD_PUTS("CMDQ encountered error: CERROR_ABT");
		break;
	case CERROR_ATC_INV_SYNC:
		print_host_some_cmds(dev);
		PKVM_SMMU_MOD_PUTS(
			"CMDQ encountered error: CERROR_ATC_INV_SYNC");
		break;
	default:
		print_host_some_cmds(dev);
		PKVM_SMMU_MOD_PUTS("CMDQ encountered error: UNKNOWN");
		break;
	}
	gerror_n_reg = gerror_n_reg ^ CMDQ_ERR_MASK;
	mmio_write32_offset(smmuv3->base_addr, offset_n, gerror_n_reg);
}

static inline uint32_t find_offset_next_wr_idx(smmu_device_t *dev,
					       uint32_t current_idx,
					       uint32_t prod_wrap)
{
	uint32_t next_idx;
	uint32_t max_idx;
	uint32_t wrap_bit_set;
	struct smmuv3_driver *smmuv3 = dev->smmuv3;

	if (smmuv3->prop.cmdq_entries_log2 > 31) {
		PKVM_SMMU_MOD_PUTS("cmdq_entries_log2 overflow:",
				   smmuv3->prop.cmdq_entries_log2);
		return 0;
	}
	max_idx = (1U << smmuv3->prop.cmdq_entries_log2) - 1;

	if (current_idx > max_idx)
		PKVM_SMMU_MOD_PUTS("Prod idx overflow");

	if (current_idx < max_idx) {
		next_idx = current_idx + 1;
		return next_idx | prod_wrap;
	}

	/*
	 * If current write index is already at the end, we need to wrap
	 * it around i.e, start from 0 and toggle wrap bit
	 */
	next_idx = 0;
	wrap_bit_set = 1U << smmuv3->prop.cmdq_entries_log2;

	if (prod_wrap == 0)
		return next_idx | wrap_bit_set;

	return next_idx;
}

/* write prod */
static void update_cmdq_prod(smmu_device_t *dev, uint32_t expect_idx)
{
	uint32_t prod_index_val;
	struct smmuv3_driver *smmuv3 = dev->smmuv3;

	mmio_write32(smmuv3->cmd_queue.prod_reg_base, expect_idx);
	prod_index_val = mmio_read32(smmuv3->cmd_queue.prod_reg_base);
	/* check prod reg value is correct */
	if (prod_index_val != expect_idx) {
		PKVM_SMMU_MOD_PUTS("expect index, HW prod index no match");
		PKVM_SMMU_MOD_PUTS("expect index , HW prod index:", expect_idx,
				   prod_index_val);
	}
}

void print_prod_cons(smmu_device_t *dev)
{
	PKVM_SMMU_MOD_PUTS("smmu_id= hw_read cons= prod=", dev->smmu_id,
			   mmio_read32(dev->smmuv3->cmd_queue.cons_reg_base),
			   mmio_read32(dev->smmuv3->cmd_queue.prod_reg_base));
	PKVM_SMMU_MOD_PUTS("guest cons= prod=", dev->guest_cons_reg,
		dev->guest_prod_reg);
	PKVM_SMMU_MOD_PUTS(
		"host cons= prod=", dev->pre_host_cons_reg, dev->pre_host_prod_reg);
	pkvm_smmu_ops->puts("smmu_id=");
	pkvm_smmu_ops->putx64(dev->smmu_id);
	pkvm_smmu_ops->puts("hw_read_cons=");
	pkvm_smmu_ops->putx64(
		mmio_read32(dev->smmuv3->cmd_queue.cons_reg_base));
	pkvm_smmu_ops->puts("hw_read_prod=");
	pkvm_smmu_ops->putx64(
		mmio_read32(dev->smmuv3->cmd_queue.prod_reg_base));
	pkvm_smmu_ops->puts("guest_cons=");
	pkvm_smmu_ops->putx64(dev->guest_cons_reg);
	pkvm_smmu_ops->puts("guest_prod=");
	pkvm_smmu_ops->putx64(dev->guest_prod_reg);
	pkvm_smmu_ops->puts("pre_host_cons=");
	pkvm_smmu_ops->putx64(dev->pre_host_cons_reg);
	pkvm_smmu_ops->puts("pre_host_prod=");
	pkvm_smmu_ops->putx64(dev->pre_host_prod_reg);
}

void print_host_some_cmds(smmu_device_t *dev)
{
	print_host_cmds(dev, CMDS_PRINT_PRE_COUNT, 0);
}

void print_host_cmds(smmu_device_t *dev, uint32_t pre_cmds_count, uint32_t post_cmds_count)
{
	struct smmuv3_driver *smmuv3 = dev->smmuv3;
	uint64_t index_mask;
	uint64_t cons_reg, prod_reg;
	uint64_t *cmd_target;
	uint64_t cons_idx, prod_idx, cons_offset, dump_idx, cmds_count;
	uint64_t i;
	uint64_t max_idx;

	if (smmuv3->prop.cmdq_entries_log2 > 31) {
		PKVM_SMMU_MOD_PUTS("cmdq_entries_log2 overflow:",
				   smmuv3->prop.cmdq_entries_log2);
		return;
	}
	max_idx = ALL_1s(smmuv3->prop.cmdq_entries_log2);
	index_mask = ALL_1s(smmuv3->prop.cmdq_entries_log2);
	prod_reg = mmio_read32(smmuv3->cmd_queue.prod_reg_base);
	cons_reg = mmio_read32(smmuv3->cmd_queue.cons_reg_base);
	cons_idx = cons_reg & index_mask;
	prod_idx = cons_reg & index_mask;
	if (post_cmds_count > (~0ULL) - cons_idx) {
		PKVM_SMMU_MOD_PUTS("dump_idx overflow");
		return;
	}
	dump_idx = cons_idx + post_cmds_count;
	cmds_count = pre_cmds_count + post_cmds_count;

	if (cmds_count == 0)
		return;

	print_prod_cons(dev);
	cmd_target = (void *)((uint8_t *)smmuv3->cmd_queue.q_base);
	if ((cons_idx == 0 && prod_idx == 0) || cmd_target == NULL) {
		PKVM_SMMU_MOD_PUTS("cons = prod = 0");
		return;
	}

	if (dump_idx > (cmds_count - 1)) {
		for (i = 0; i < cmds_count; i++) {
			cons_offset = (dump_idx - i) * CMD_SIZE;
			cmd_target =
				(void *)((uint8_t *)smmuv3->cmd_queue.q_base +
					 cons_offset);
			PKVM_SMMU_MOD_PUTS("cmd= ", (dump_idx - i),
					   cmd_target[0], cmd_target[1]);
			pkvm_smmu_ops->puts("cmd_idx=");
			pkvm_smmu_ops->putx64((dump_idx - i));
			pkvm_smmu_ops->puts("cmd[0]");
			pkvm_smmu_ops->putx64(cmd_target[0]);
			pkvm_smmu_ops->puts("cmd[1]");
			pkvm_smmu_ops->putx64(cmd_target[1]);
		}
	} else {
		for (i = dump_idx + 1; i > 0; i--) {
			cons_offset = (i - 1) * CMD_SIZE;
			cmd_target =
				(void *)((uint8_t *)smmuv3->cmd_queue.q_base +
					 cons_offset);
			PKVM_SMMU_MOD_PUTS("cmd= ", (i - 1), cmd_target[0],
					   cmd_target[1]);
			pkvm_smmu_ops->puts("cmd_idx=");
			pkvm_smmu_ops->putx64(i);
			pkvm_smmu_ops->puts("cmd[0]");
			pkvm_smmu_ops->putx64(cmd_target[0]);
			pkvm_smmu_ops->puts("cmd[1]");
			pkvm_smmu_ops->putx64(cmd_target[1]);
		}
		if ((cmds_count - (dump_idx + 1)) > max_idx) {
			PKVM_SMMU_MOD_PUTS("wraparound cmds underflow");
			return;
		}
		for (i = max_idx + 1;
		     i > max_idx - (cmds_count - (dump_idx + 1)); i--) {
			cons_offset = (i - 1) * CMD_SIZE;
			cmd_target =
				(void *)((uint8_t *)smmuv3->cmd_queue.q_base +
					 cons_offset);
			PKVM_SMMU_MOD_PUTS("cmd= ", (i - 1), cmd_target[0],
					   cmd_target[1]);
			pkvm_smmu_ops->puts("cmd_idx=");
			pkvm_smmu_ops->putx64(i);
			pkvm_smmu_ops->puts("cmd[0]");
			pkvm_smmu_ops->putx64(cmd_target[0]);
			pkvm_smmu_ops->puts("cmd[1]");
			pkvm_smmu_ops->putx64(cmd_target[1]);
		}
	}
}

int smmuv3_issue_cmd(smmu_device_t *dev, uint64_t *cmd)
{
	uint32_t prod_idx;
	uint32_t cons_idx;
	uint32_t prod_wrap;
	uint32_t cons_wrap;
	uint32_t prod_reg;
	uint32_t cons_reg;
	uint64_t index_mask;
	uint32_t q_max_entries;
	uint32_t q_empty_slots;
	void *cmd_target;
	uint32_t next_wr_idx;
	uint32_t current_wr_idx;
	bool cmd_issue_done;
	struct smmuv3_driver *smmuv3;
	uint64_t cmdq_base_reg_value, cmdq_base_address;

	cmd_issue_done = 0;
	smmuv3 = dev->smmuv3;
	if (smmuv3->prop.cmdq_entries_log2 > 31) {
		PKVM_SMMU_MOD_PUTS("cmdq_entries_log2 overflow:",
				   smmuv3->prop.cmdq_entries_log2);
		return false;
	}
	q_max_entries = 1U << smmuv3->prop.cmdq_entries_log2;
	index_mask = ALL_1s(smmuv3->prop.cmdq_entries_log2);

	/* use lock to make sure that cmd issue is correct */
	hyp_spin_lock(&smmuv3->cmd_queue.cmdq_issue_lock);

	prod_reg = mmio_read32(smmuv3->cmd_queue.prod_reg_base);

	if (dev->pre_host_prod_reg != prod_reg) {
		PKVM_SMMU_MOD_PUTS("dev->pre_host_prod_reg != prod_reg",
				   dev->pre_host_prod_reg, prod_reg);
		pkvm_smmu_ops->puts("dev->pre_host_prod_reg != prod_reg");
		pkvm_smmu_ops->putx64(dev->pre_host_prod_reg);
		pkvm_smmu_ops->putx64(prod_reg);
		print_host_some_cmds(dev);
	}
	prod_wrap =
		EXTRACT(prod_reg, smmuv3->prop.cmdq_entries_log2, WRAP_MASK);
	prod_idx = prod_reg & index_mask;
	cons_reg = mmio_read32(smmuv3->cmd_queue.cons_reg_base);
	cons_wrap =
		EXTRACT(cons_reg, smmuv3->prop.cmdq_entries_log2, WRAP_MASK);
	cons_idx = cons_reg & index_mask;

	smmuv3_show_cmdq_err(dev);

	if (prod_wrap == cons_wrap) {
		if (prod_idx < cons_idx) {
			PKVM_SMMU_MOD_PUTS(
				"Invalid queue state: prod < cons with same wrap",
				prod_idx, cons_idx);
			cmd_issue_done = 0;
			goto out;
		}
		q_empty_slots = q_max_entries - (prod_idx - cons_idx);
	} else {
		if (cons_idx < prod_idx) {
			PKVM_SMMU_MOD_PUTS(
				"Invalid queue state: cons < prod with diff wrap",
				cons_idx, prod_idx);
			cmd_issue_done = 0;
			goto out;
		}
		q_empty_slots = cons_idx - prod_idx;
	}

	if (q_empty_slots == 0) {
		cmd_issue_done = 0;
		PKVM_SMMU_MOD_PUTS("no q_empty_slots");
		goto out;
	}
	/* check cmdq base reg, before issue cmd */
	cmdq_base_reg_value = mmio_read64(smmuv3->base_addr + CMDQ_BASE);
	cmdq_base_address = (uint64_t)smmu_get_cmdq_buf_pa(dev->smmu_id);

	if ((cmdq_base_reg_value & SMMU_CMDQ_BASE_ADDR_MASK) !=
	    cmdq_base_address) {
		PKVM_SMMU_MOD_PUTS(
			"correct cmdq base address is, but cmdq base reg does't match");
		PKVM_SMMU_MOD_PUTS("cmdq base address id= correct= hw_read=",
				   dev->smmu_id, cmdq_base_address, cmdq_base_reg_value);
	}
	current_wr_idx = prod_idx;
	cmd_target = (void *)((uint8_t *)smmuv3->cmd_queue.q_base +
			      (uint64_t)current_wr_idx * CMD_SIZE);
	push_entry_to_cmdq(cmd_target, cmd);
	next_wr_idx = find_offset_next_wr_idx(
		dev, current_wr_idx,
		(prod_wrap << smmuv3->prop.cmdq_entries_log2));

	/*
	 * Host(PE) updates the register indicating the next empty space in queue
	 */
	update_cmdq_prod(dev, next_wr_idx);
	dev->pre_host_prod_reg = mmio_read32(smmuv3->cmd_queue.prod_reg_base);

	cmd_issue_done = 1;
out:
	hyp_spin_unlock(&smmuv3->cmd_queue.cmdq_issue_lock);
	return cmd_issue_done ? true : false;
}

/* make sure that all cmds in the cmdq have been executed */
int smmuv3_rd_meets_wr_idx(smmu_device_t *dev)
{
	volatile unsigned int attempts;
	uint32_t prod_reg;
	uint32_t cons_reg;
	uint32_t prod_idx;
	uint32_t cons_idx;
	uint32_t prod_wrap;
	uint32_t cons_wrap;
	uint64_t index_mask;
	struct smmuv3_driver *smmuv3 = dev->smmuv3;

	if (smmuv3->prop.cmdq_entries_log2 > 31) {
		PKVM_SMMU_MOD_PUTS("cmdq_entries_log2 overflow:",
				   smmuv3->prop.cmdq_entries_log2);
		return false;
	}

	index_mask = ALL_1s(smmuv3->prop.cmdq_entries_log2);
	prod_reg = mmio_read32(smmuv3->cmd_queue.prod_reg_base);
	prod_wrap =
		EXTRACT(prod_reg, smmuv3->prop.cmdq_entries_log2, WRAP_MASK);
	prod_idx = prod_reg & index_mask;
	cons_reg = mmio_read32(smmuv3->cmd_queue.cons_reg_base);
	cons_wrap =
		EXTRACT(cons_reg, smmuv3->prop.cmdq_entries_log2, WRAP_MASK);
	cons_idx = cons_reg & index_mask;

	attempts = 0;
	while (attempts < 6000) {
		if ((cons_wrap == prod_wrap) && (prod_idx == cons_idx)) {
			dev->pre_host_cons_reg = cons_reg;
			return true;
		}
		/*
		 * to avoid infinite polling, check whether cmdq has error or not.
		 * if cmdq has error, fix error first. otherwise, cmdq can not handle
		 * cmd any more, which makes infinite polling.
		 */
		smmuv3_show_cmdq_err(dev);
		cons_reg = mmio_read32(smmuv3->cmd_queue.cons_reg_base);
		cons_wrap = EXTRACT(cons_reg, smmuv3->prop.cmdq_entries_log2,
				    WRAP_MASK);
		cons_idx = cons_reg & index_mask;
		attempts++;
	}
	PKVM_SMMU_MOD_PUTS("SMMUv3: Timeout CMDQ: id, CONS_REG, PROD_REG",
			   dev->smmu_id, cons_reg, prod_reg);
	return false;
}
