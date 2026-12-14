// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <asm/alternative-macros.h>
#include <asm/barrier.h>
#include <asm/kvm_arm.h>
#include <asm/kvm_mmu.h>
#include <asm/kvm_pkvm_module.h>
#include <asm/io.h>
#include <asm/kvm_host.h>
#include <asm/processor.h>
#include <asm/kvm_hyp.h>
#include <linux/arm-smccc.h>
#include <pkvm_mgmt/trap_handler.h>
#include <nvhe/iommu.h>
#include <nvhe/memory.h>
#include <clocksource/arm_arch_timer.h>

#include "pkvm_smmu_hyp.h"
#include "smmu.h"
#include "smmu_mgmt.h"
#include "mpool.h"
#include "malloc.h"

#ifdef memset
#undef memset
#endif
#ifdef memcpy
#undef memcpy
#endif

#define __pkvm_hyp_donate_host(x, y) CALL_FROM_OPS(hyp_donate_host, x, y)
#define __pkvm_host_donate_hyp(x, y) CALL_FROM_OPS(host_donate_hyp, x, y)
#define kvm_iommu_snapshot_host_stage2(x) CALL_FROM_OPS(iommu_snapshot_host_stage2, x)

void *memset(void *dst, int c, size_t count)
{
	return CALL_FROM_OPS(memset, dst, c, count);
}

void *memcpy(void *dst, const void *src, size_t count)
{
	return CALL_FROM_OPS(memcpy, dst, src, count);
}

#define DEFAULT_CACHELINE_SIZE (0x40UL)
#define DEFAULT_CACHELINE_MASK (~(DEFAULT_CACHELINE_SIZE - 1UL))
static void flush_dcache(unsigned long start, unsigned long end)
{
	unsigned long base;

	base = start & DEFAULT_CACHELINE_MASK;

	for (; base < end; base += DEFAULT_CACHELINE_SIZE)
		asm volatile("dc civac, %0" ::"r"(base) : "memory");

	asm volatile("dsb sy" : : : "memory");
	asm volatile("dmb sy");
}

typedef unsigned long paddr_t;
typedef uintptr_t vaddr_t;
typedef unsigned long size_t;
static unsigned int ste_init_bypass_times;
/* 3 phase for partial initial to avoid long stall in el2 */
static int mem_init_phase;
/* default 0: disable hw dvm */
static void *dvm_mi_va_base;
/* backup/restore infra tcu dvm_connect in here for WA*/
static int infra_smmu_need_dvm_connect;

unsigned int smmu_devices_count;
smmu_device_t *smmu_devices[SMMU_ID_NUM];

static smmu_device_t smmu_dev_struct[SMMU_ID_NUM];
static struct smmuv3_driver smmuv3_driver_struct[SMMU_ID_NUM];
static uint32_t smmu_idx_dev;
static uint32_t smmu_idx_driver;
uint32_t smmu_debug_mode;
static hyp_spinlock_t hw_dvm_lock __aligned(4);
unsigned int hw_dvm_print_count;

DEFINE_HYP_SPINLOCK(smmu_all_vm_lock);
#define IOMMU_DRIVER_MEM_PFN_MAX (100U)
#define IDMAP_DEFRAG_THRESHOLD (4U)
static uint32_t idmap_defrag_counter;

struct fmpt {
	u64 *smpt;
	u64 mem_order;
};

struct mpt {
	/* Memory used by IOMMU driver */
	struct fmpt fmpt[IOMMU_DRIVER_MEM_PFN_MAX];
	u32 mem_block_num;
};

struct mpt hyp_mpool;

enum setup_vm_ops {
	DEFAULT_VMID = 0,
	VM_NO_MAP_MBLOCK,
	S2_BYPASS_SID,
	VMID,
	SID,
	IDENTITY_MAP_MODE,
	IDENTITY_MAP,
	IDENTITY_UNMAP,
	IDENTITY_MAP_MBLOCK,
	IDENTITY_UNMAP_MBLOCK,
	IDENTITY_MAP_MBLOCK_EXCLUSIVE,
	IPA_GRANULE,
	DEFAULT_S2SH0_COH,
};

uint32_t has_dma_coherent_in_devices(void)
{
	unsigned int i, dma_coherent_dev_count = 0;

	for (i = 0; i < smmu_devices_count; i++) {
		if (smmu_devices[i]->dma_coherent == 1) {
			if (dma_coherent_dev_count >= UINT_MAX) {
				PKVM_SMMU_MOD_PUTS(
					"dma_coherent_dev_count overflow");
				break;
			}
			dma_coherent_dev_count++;
		}
	}

	return dma_coherent_dev_count;
}

#if 0
uint32_t has_dma_coherent_by_smmu_id(uint32_t smmu_id)
{
	unsigned int i;

	for (i = 0; i < smmu_devices_count; i++)
		if (smmu_devices[i]->smmu_id == smmu_id &&
		    smmu_devices[i]->dma_coherent)
			return 1;
	return 0;
}
#endif

/* get smmu hw semaphore to make sure smmu hw power keep on */
static int get_target_smmu_hw_semaphore(smmu_device_t *source_smmu_dev)
{
	/* power_status==0 => power on; !=0 => power off */
	unsigned int power_status = UINT_MAX;
	struct arm_smccc_res smc_res;
	unsigned int smmu_id, sip_id;

	sip_id = MTK_SIP_HYP_SMMU_CONTROL;
	smmu_id = source_smmu_dev->smmu_id;
	arm_smccc_1_1_smc(sip_id, HYP_SMMU_PM_GET, smmu_id, 0, 0, 0, 0, 0,
			  &smc_res);

	if (smc_res.a0 > UINT_MAX) {
		PKVM_SMMU_MOD_PUTS("smc result value overflow");
		return -1;
	}
	power_status = (unsigned int)smc_res.a0;
	if (power_status == sip_id) {
		PKVM_SMMU_MOD_PUTS("smc fail because not support");
		WARN_ON(1);
		return -1;
	}

	return power_status;
}

/* put smmu hw semaphore */
static void put_target_smmu_hw_semaphore(smmu_device_t *source_smmu_dev)
{
	struct arm_smccc_res smc_res;
	unsigned int smmu_id, sip_id;

	sip_id = MTK_SIP_HYP_SMMU_CONTROL;
	smmu_id = source_smmu_dev->smmu_id;
	arm_smccc_1_1_smc(sip_id, HYP_SMMU_PM_PUT, smmu_id, 0, 0, 0, 0, 0,
			  &smc_res);
}

/* check smmu el1 cmdq enable status */
static bool el1_smmu_cmdq_enable(smmu_device_t *smmu_dev)
{
	return (smmu_dev->guest_cmdq_regval) ? true : false;
}

/* software DVM */
static void broadcast_cmd_to_all_smmu(uint64_t *cmd0, uint64_t *cmd1)
{
	unsigned int subsys_smmu = 0;
	smmu_device_t *smmu_dev = NULL;
	uint64_t cmd_sync[CMD_SIZE_DW] = { 0ULL };
	int ret = 0;
	u64 start_us, diff_us = 0, warn_us = SMMU_TIME_OUT_3MS /* 3ms */;

	construct_cmd_sync(cmd_sync);
	for (subsys_smmu = 0; subsys_smmu < smmu_devices_count; subsys_smmu++) {
		smmu_dev = smmu_devices[subsys_smmu];
		/* not only check smmu power status but also check smmuv3_queue
		 * structure has been init. if both condiitons are true, then issue
		 * broascast cmd to the smmu cmdq.
		 */
		if (!el1_smmu_cmdq_enable(smmu_dev))
			continue;
		hyp_spin_lock(&smmu_dev->cmdq_batch_lock);
		ret = get_target_smmu_hw_semaphore(smmu_dev);
		if (ret == SMMU_POWER_ON) {
			start_us = pkvm_time_get_us();
			/* cmd0 for linux-vm */
			if (!smmuv3_issue_cmd(smmu_dev, cmd0))
				PKVM_SMMU_MOD_PUTS("issue cmd0 fail", smmu_dev->smmu_id);
			/* cmd1 for protected-vm */
			if (!smmuv3_issue_cmd(smmu_dev, cmd1))
				PKVM_SMMU_MOD_PUTS("issue cmd1 fail", smmu_dev->smmu_id);
			/* cmd sync */
			if (!smmuv3_issue_cmd(smmu_dev, cmd_sync))
				PKVM_SMMU_MOD_PUTS("cmd sync fail", smmu_dev->smmu_id);
			/* make sure that all cmds in this batch have been finished */
			smmuv3_rd_meets_wr_idx(smmu_dev);
			put_target_smmu_hw_semaphore(smmu_dev);
			diff_us = pkvm_time_get_us() - start_us;
			if (diff_us > warn_us)
				PKVM_SMMU_MOD_PUTS(
					"WARNING: hold hw semaphore too long: id, diff, warn",
					smmu_dev->smmu_id, diff_us, warn_us);
		}
		hyp_spin_unlock(&smmu_dev->cmdq_batch_lock);
	}
}

/*
 * Check SMMUEN bit in the CR0ACK guest register value to make sure that
 * SMMU has been initialized successfully.
 * Why do not access cr0ack register directly?
 * Cause, register may not have power, when accessing it. Besides,
 * guest_cr0ack_regval correctly imitiates guest use situation.
 */
static bool smmu_init_done(smmu_device_t *smmu_dev)
{
	return (smmu_dev->guest_cr0ack_regval  & SMMU_EN) ? true : false;
}

/*
 * Dump DVM MI register for debug purpose.
 * 1. FIFO register: Number of pending dvm messages,
 * 2. OSTD register: Number of waiting response dvm messages,
 */
static unsigned int hw_dvm_check(void);
static void dvm_mi_reg_debug_dump(void)
{
	if (hw_dvm_check() == HW_DVM_DISABLE)
		return;
	if (!dvm_mi_va_base) {
		PKVM_SMMU_MOD_PUTS("dvm mi va is NULL");
		return;
	}

	/* FIFO register dump */
	PKVM_SMMU_MOD_PUTS(
		"AC_FIFO, CR_FIFO =", readl((void *)(dvm_mi_va_base + AC_FIFO)),
		readl((void *)(dvm_mi_va_base + CR_FIFO)));
	PKVM_SMMU_MOD_PUTS("AR_FIFO, AW_R_FIFO =",
			   readl((void *)(dvm_mi_va_base + AR_FIFO)),
			   readl((void *)(dvm_mi_va_base + AW_R_FIFO)));

	/* OSTD register dump */
	PKVM_SMMU_MOD_PUTS("ACP_OSTD_CNT_0, ACP_OSTD_CNT_1",
			   readl((void *)(dvm_mi_va_base + ACP_OSTD_CNT_0)),
			   readl((void *)(dvm_mi_va_base + ACP_OSTD_CNT_1)));
	PKVM_SMMU_MOD_PUTS("AC_OSTD_CNT, AR_OSTD_CNT",
			   readl((void *)(dvm_mi_va_base + AC_OSTD_CNT)),
			   readl((void *)(dvm_mi_va_base + AR_OSTD_CNT)));
	PKVM_SMMU_MOD_PUTS("SYNC_OSTD_CNT_0, SYNC_OSTD_CNT_1",
			   readl((void *)(dvm_mi_va_base + SYNC_OSTD_CNT_0)),
			   readl((void *)(dvm_mi_va_base + SYNC_OSTD_CNT_1)));
	PKVM_SMMU_MOD_PUTS("COMP_OSTD_CNT, AW_OSTD_CNT",
			   readl((void *)(dvm_mi_va_base + COMP_OSTD_CNT)),
			   readl((void *)(dvm_mi_va_base + AW_OSTD_CNT)));
	PKVM_SMMU_MOD_PUTS("W_OSTD_CNT, AOL_OSTD_CNT_0 AOL_OSTD_CNT_1",
			   readl((void *)(dvm_mi_va_base + W_OSTD_CNT)),
			   readl((void *)(dvm_mi_va_base + AOL_OSTD_CNT_0)),
			   readl((void *)(dvm_mi_va_base + AOL_OSTD_CNT_1)));
}

/*
 * Issuie HW DVM Requirements:
 * 1. DVM MI register should be mapped to Hypervisor,
 * 2. All subsys SMMU can use DVM methods,
 * 2-1. All subsys SMMU init done,
 * 2-2. All subsys SMMU CR2 PTM should be set to 0,
 * 2-3. TCU PCTRL path must be enable,
 */
static unsigned int hw_dvm_check(void)
{
	unsigned int subsys_smmu = 0;
	smmu_device_t *smmu_dev = NULL;

	if (!dvm_mi_va_base) {
		PKVM_SMMU_MOD_PUTS("dvm_mi register does not mapping");
		return HW_DVM_DISABLE;
	}

	for (subsys_smmu = 0; subsys_smmu < smmu_devices_count; subsys_smmu++) {
		smmu_dev = smmu_devices[subsys_smmu];
		if (!smmu_init_done(smmu_dev)) {
			/* SMMU have not been initialized yet, next time try again */
			return HW_DVM_RETRY;
		}

		if (smmu_dev->cr2_value & CR2_PTM) {
			/*
			 * PTM set to 1 means SMMU does not participate in broadcast
			 * TLB maintenance.
			 */
			/* PKVM_SMMU_MOD_PUTS("PTM is set"); */
			return HW_DVM_DISABLE;
		}

		/*
		 * Check TCU pctrl enable state:
		 * No need, cause this logic has been checked in
		 * the function pctrl_enable, which is in the pkvm_smmu_host.c
		 */
	}
	/* PKVM_SMMU_MOD_PUTS("hw_dvm: good to go"); */
	return HW_DVM_ENABLE;
}

/* MCUSYS and DVM_MI connect */
static bool dvm_mi_cpu_connect(void)
{
	void *reg_address_va = NULL;
	uint32_t polling_times = 0;
	uint32_t reg_value = 0;

	if (!dvm_mi_va_base) {
		PKVM_SMMU_MOD_PUTS("dvm mi va is NULL");
		return false;
	}

	reg_address_va = (void *)(dvm_mi_va_base + DVM_MI_DVM_CTRL);
	reg_value = readl(reg_address_va);

	/* Check dvm mi and mcusys connect status */
	switch ((reg_value & SYSCO_STATUS_MASK)) {
	case DVM_CONNECTED:
		/* DVM has already connected with MCUSYS */
		return true;
	case DVM_EN_ACK:
		/*
		 * In this case, coherency connection signaling states is
		 * Disconnect(SYSCOREQ == 0 && SYSACK == 1). In the connect
		 * flow, this probably means that coherency connection
		 * signaling states is incorrect now.
		 */
		PKVM_SMMU_MOD_PUTS("Unexpected dvm status");
		break;
	case DVM_DISCONNECTED:
		/* Connect system coherence to MCUSYS */
		writel((reg_value | DVM_EN_REQ), reg_address_va);
		fallthrough;
	case DVM_EN_REQ:
		for (polling_times = 0; polling_times < MAX_POLLING_TIME;
			polling_times++) {
			/* Polling until connect success */
			if ((readl(reg_address_va) & SYSCO_STATUS_MASK)	==
				 DVM_CONNECTED)
				return true;
		}
		PKVM_SMMU_MOD_PUTS("hw_dvm: connect cpu timeout", polling_times);
		break;
	default:
		break;
	}

	dvm_mi_reg_debug_dump();
	return false;
}

/* MCUSYS and DVM_MI disconnect */
static void dvm_mi_cpu_disconnect(void)
{
	void *reg_address_va = NULL;
	uint32_t polling_times = 0;
	uint32_t reg_value = 0;

	if (!dvm_mi_va_base) {
		PKVM_SMMU_MOD_PUTS("hw_dvm: dvm mi va is NULL");
		return;
	}

	reg_address_va = (void *)(dvm_mi_va_base + DVM_MI_DVM_CTRL);
	reg_value = readl(reg_address_va);

	/* Check dvm mi and mcusys connect status */
	switch ((reg_value & SYSCO_STATUS_MASK)) {
	case DVM_DISCONNECTED:
		/* DVM has already disconnected with MCUSYS */
		return;
	case DVM_EN_REQ:
		/*
		 * In this case, coherency connection signaling states is
		 * Connect(SYSCOREQ == 1 && SYSACK == 0). In the disconnect
		 * flow, this probably means that coherency connection
		 * signaling states is incorrect now.
		 */
		PKVM_SMMU_MOD_PUTS("Unexpected dvm status");
		break;
	case DVM_CONNECTED:
		/* Disconnect system coherence to MCUSYS */
		writel((reg_value & (~DVM_EN_REQ)), reg_address_va);
		fallthrough;
	case DVM_EN_ACK:
		for (polling_times = 0; polling_times < MAX_POLLING_TIME;
			polling_times++) {
			/* Polling until connect success */
			if ((readl(reg_address_va) & SYSCO_STATUS_MASK) ==
				 DVM_DISCONNECTED)
				return;
		}
		PKVM_SMMU_MOD_PUTS("hw_dvm: disconnect cpu timeout", polling_times);
		break;
	default:
		break;
	}

	dvm_mi_reg_debug_dump();
	return;
}

static void issue_sw_dvm(void)
{
	uint64_t cmd0[CMD_SIZE_DW];
	uint64_t cmd1[CMD_SIZE_DW];

	construct_cmd_tlbi_s12_vmall(cmd0, 0);
	construct_cmd_tlbi_s12_vmall(cmd1, 1);
	broadcast_cmd_to_all_smmu(cmd0, cmd1);
}

/*
 * Issue TLBI command from CPU to SMMU:
 * AllE1IS: Invalidate stage 1 or stage 2 TLB entries with any VMID,
 * VMALLS12E1IS: Invalidate stage 1 or stage 2 TLB entries with current VMID,
 */
static void issue_tlbi(void)
{
	dsb(ish);
	__tlbi(alle1is);
	dsb(ish);
}

/* according address to justify the address is belonged in which subsys smmu */
static smmu_device_t *get_smmu_dev_from_id(unsigned long smmu_id)
{
	unsigned int subsys_smmu = 0;
	smmu_device_t *smmu_dev = NULL;

	if (smmu_id >= SMMU_ID_NUM) {
		PKVM_SMMU_MOD_PUTS("get id failed", smmu_id);
		return NULL;
	}
	for (subsys_smmu = 0; subsys_smmu < smmu_devices_count; subsys_smmu++) {
		smmu_dev = smmu_devices[subsys_smmu];
		if (smmu_dev->smmu_id == (unsigned int)smmu_id)
			return smmu_dev;
	}
	return NULL;
}

/*
 * Workaround: This connection should implemented in the BK/RS flow.
 * This function connect infra smmu dvm and dvm mi
 */
static bool check_infra_smmu_need_dvm_connect(smmu_device_t *smmu_dev)
{
	void *reg_address_va = NULL;

	if (!smmu_dev) {
		PKVM_SMMU_MOD_PUTS("dvm get smmu device failed");
		return false;
	}
	if (!smmu_dev->reg_base_va_addr) {
		PKVM_SMMU_MOD_PUTS("reg base va is NULL, skip disconnect");
		return false;
	}

	reg_address_va = (void *)(smmu_dev->reg_base_va_addr +
				  smmu_dev->wp_reg_offset + SMMUWP_GLB_CTL0);
	if ((readl(reg_address_va) & GLB_CTL0_CFG_AUTO_BKRS_DVM_EN))
		return false;

	PKVM_SMMU_MOD_PUTS("infra smmu need dvm connect");
	return true;
}

static bool connect_infra_smmu_and_dvm_mi(void)
{
	uint32_t polling_times = 0;
	void *reg_address_va = NULL;
	smmu_device_t *smmu_dev = NULL;

	smmu_dev = get_smmu_dev_from_id(SMMU_SOC);
	if (!smmu_dev) {
		PKVM_SMMU_MOD_PUTS("dvm get smmu device failed");
		return false;
	}
	if (!smmu_dev->reg_base_va_addr) {
		PKVM_SMMU_MOD_PUTS("reg base va is NULL, skip disconnect");
		return false;
	}

	reg_address_va = (void *)(smmu_dev->reg_base_va_addr +
				  smmu_dev->wp_reg_offset + SMMUWP_TCU_CTL4);
	writel(0x1, reg_address_va);
	for (polling_times = 0; polling_times < MAX_POLLING_TIME; polling_times++) {
		if ((readl(reg_address_va) & 0x3) == 0x3)
			return true;
	}
	PKVM_SMMU_MOD_PUTS("hw_dvm:smmu->dvm_mi connect timeout");

	return false;
}

/*
 * Workaround: This connection should implemented in the BK/RS flow.
 * This function disconnect infra smmu dvm and dvm mi
 */
static void disconnect_infra_smmu_and_dvm_mi(void)
{
	uint32_t polling_times = 0;
	void *reg_address_va = NULL;
	smmu_device_t *smmu_dev = NULL;

	smmu_dev = get_smmu_dev_from_id(SMMU_SOC);
	if (!smmu_dev) {
		PKVM_SMMU_MOD_PUTS("get smmu device failed");
		return;
	}
	if (!smmu_dev->reg_base_va_addr) {
		PKVM_SMMU_MOD_PUTS("reg base va is NULL, skip disconnect");
		return;
	}

	reg_address_va = (void *)(smmu_dev->reg_base_va_addr +
				  smmu_dev->wp_reg_offset + SMMUWP_TCU_CTL4);
	writel(0x0, reg_address_va);
	for (polling_times = 0; polling_times < MAX_POLLING_TIME; polling_times++) {
		if ((readl(reg_address_va) & 0x3) == 0x0)
			return;
	}
	PKVM_SMMU_MOD_PUTS("hw_dvm:smmu->dvm_mi disconnect timeout");
	dvm_mi_reg_debug_dump();
}

static void issue_hw_dvm(void)
{
	u64 time0_us = 0, time1_us = 0, warn_us = SMMU_TIME_OUT_3MS;

	time0_us = pkvm_time_get_us();
	if (infra_smmu_need_dvm_connect) {
		if (!connect_infra_smmu_and_dvm_mi()) {
			PKVM_SMMU_MOD_PUTS("hw_dvm:connect infra_smmu->dvm_mi fail");
			pkvm_smmu_ops->puts("hw_dvm:connect infra_smmu->dvm_mi fail");
			issue_sw_dvm();
			return;
		}
	}

	hyp_spin_lock(&hw_dvm_lock);
	if (!dvm_mi_cpu_connect()) {
		PKVM_SMMU_MOD_PUTS("hw_dvm:connect dvm_mi->cpu fail trigger sw_dvm");
		pkvm_smmu_ops->puts("hw_dvm:connect dvm_mi->cpu fail trigger sw_dvm");
		issue_sw_dvm();
		if (infra_smmu_need_dvm_connect)
			disconnect_infra_smmu_and_dvm_mi();
		hyp_spin_unlock(&hw_dvm_lock);
		return;
	}

	issue_tlbi();
	dvm_mi_cpu_disconnect();
	hyp_spin_unlock(&hw_dvm_lock);

	if (infra_smmu_need_dvm_connect)
		disconnect_infra_smmu_and_dvm_mi();

	time1_us = pkvm_time_get_us();

	if (time1_us > time0_us && (time1_us - time0_us) > warn_us) {
		if (smmu_debug_mode) {
			if (hw_dvm_print_count % 4 == 0)
				PKVM_SMMU_MOD_PUTS(
					"WARN: hw_dvm: tlbi cnt= time=",
					hw_dvm_print_count,
					(time1_us - time0_us));
			hw_dvm_print_count++;
		} else
			PKVM_SMMU_MOD_PUTS("hw_dvm: tlbi time=",
					   (time1_us - time0_us));
	} else {
		if (smmu_debug_mode) {
			if (hw_dvm_print_count % 4 == 0)
				PKVM_SMMU_MOD_PUTS("hw_dvm: tlbi cnt= ",
						   hw_dvm_print_count);
			hw_dvm_print_count++;
		}
	}
}

static void broadcast_vmalls12e1is(void)
{
	static uint32_t hw_dvm_state = HW_DVM_RETRY;

	if (hw_dvm_state == HW_DVM_RETRY)
		hw_dvm_state = hw_dvm_check();

	/* SW DVM */
	if ((hw_dvm_state == HW_DVM_DISABLE) || (hw_dvm_state == HW_DVM_RETRY)) {
		issue_sw_dvm();
		return;
	}

	/* HW DVM */
	issue_hw_dvm();
}

void mtk_smmu_sync(void)
{
	broadcast_vmalls12e1is();
}

static bool unshare_memory_from_hyp(uint64_t region_start, uint64_t region_size)
{
	int ret = 0;
	uint64_t unshare_idx, region_pfn = region_start >> PAGE_SHIFT,
	  pfn_total = region_size >> PAGE_SHIFT;

	/* Unpin memory region from hyp */
	pkvm_smmu_ops->unpin_shared_mem(
		(void *)(hyp_phys_to_virt((phys_addr_t)region_start)),
		(((void *)hyp_phys_to_virt((phys_addr_t)region_start)) +
		 region_size));
	/* Unshare memory region from hyp */
	for (unshare_idx = 0; unshare_idx < pfn_total; unshare_idx++) {
		ret = pkvm_smmu_ops->host_unshare_hyp(region_pfn + unshare_idx);
		if (ret) {
			PKVM_SMMU_MOD_PUTS(
				"unshare_memory_from_hyp: unshare memory fail");
			return false;
		}
	}
	return true;
}

static bool share_memory_to_hyp(uint64_t region_start, uint64_t region_size)
{
	int ret = 0;
	uint64_t share_idx, share_abort_idx, region_pfn = region_start >> PAGE_SHIFT,
	  pfn_total = region_size >> PAGE_SHIFT;

	for (share_idx = 0; share_idx < pfn_total; share_idx++) {
		if (share_idx > U64_MAX - region_pfn) {
			PKVM_SMMU_MOD_PUTS(
				"share_memory : integer overflow detected");
			goto share_abort_handle;
		}
		/* host_share_hyp's input parameter is pfn no matter kernel pa or hyp pa */
		ret = pkvm_smmu_ops->host_share_hyp(region_pfn + share_idx);

		if (ret) {
			PKVM_SMMU_MOD_PUTS(
				"share_memory_to_hyp : share memory fail");
			goto share_abort_handle;
		}
	}
	/* Pin those shared memory pages to hyp */
	ret = pkvm_smmu_ops->pin_shared_mem(
		(void *)(hyp_phys_to_virt((phys_addr_t)region_start)),
		(((void *)hyp_phys_to_virt((phys_addr_t)region_start)) +
		 region_size));

	if (ret) {
		PKVM_SMMU_MOD_PUTS("share_memory_to_hyp : pin memory fail");
		goto share_abort_handle;
	}

	return true;

share_abort_handle:
	/* Abort this memory share operation */
	for (share_abort_idx = 0; share_abort_idx < share_idx;
		 share_abort_idx++) {
		if (share_abort_idx > U64_MAX - region_pfn)
			break;
		ret = pkvm_smmu_ops->host_unshare_hyp(region_pfn + share_abort_idx);
		if (ret) {
			PKVM_SMMU_MOD_PUTS(
				"share_memory_to_hyp : host_unshare_hyp fail");
			break;
		}
	}
	return false;
}

void mtk_smmu_share(struct user_pt_regs *regs)
{
	uint64_t region_start = 0, region_size = 0;
	unsigned long smmu_id, type;
	smmu_device_t *smmu_dev = NULL;
	uint64_t **share_addr = NULL;

	regs->regs[0] = SMCCC_RET_SUCCESS;
	smmu_id = regs->regs[1];
	type = regs->regs[2];

	/* Validate smmu_id is within valid range before casting to unsigned int */
	if (smmu_id >= SMMU_ID_NUM) {
		PKVM_SMMU_MOD_PUTS("invalid smmu_id");
		return;
	}

	smmu_dev = get_smmu_dev_from_id(smmu_id);
	if (!smmu_dev) {
		PKVM_SMMU_MOD_PUTS("get smmu device failed", smmu_id);
		return;
	}
	/* region_start is memory physical address */
	switch (type) {
	case CMDQ_SHARE:
		region_start = smmu_dev->guest_cmdq_pa;
		region_size =
			MTK_SMMU_CMDQ_SIZE(smmu_dev->guest_cmdq_regval);
		share_addr = &smmu_dev->guest_cmdq_va;
		break;
	case STE_SHARE:
		region_start = smmu_dev->guest_strtab_base_pa;
		region_size = MTK_SMMU_STE_SIZE((uint32_t)readl(
			(void *)(smmu_dev->reg_base_va_addr +
					STRTAB_BASE_CFG)));
		share_addr = &smmu_dev->guest_strtab_base_va;
		if (smmu_id == SMMU_SOC) {
			infra_smmu_need_dvm_connect =
				check_infra_smmu_need_dvm_connect(smmu_dev);
		}
		break;
	default:
		PKVM_SMMU_MOD_PUTS("mtk_smmu_share : Error type=", type);
		return;
	}

	if (share_addr == NULL) {
		if (type == CMDQ_SHARE)
			PKVM_SMMU_MOD_PUTS(
				"Can't get CMDQ memory structure va");
		if (type == STE_SHARE)
			PKVM_SMMU_MOD_PUTS("Can't get STE memory structure va");
		return;
	}

	if (!share_memory_to_hyp(region_start, region_size))  {
		PKVM_SMMU_MOD_PUTS(
			"mtk_smmu_share : smmu share memory fail id=", smmu_id);
		return;
	}

	*share_addr =
		(uint64_t *)hyp_phys_to_virt((phys_addr_t)region_start);
}

void flush_dcache_range(void *ptr, uint32_t size)
{
	flush_dcache((unsigned long)ptr, (unsigned long)ptr + size);
}

/* map mblock reserve memory into pKVM and initialize global STE and cmdq memory */
/*  ARM-SMMU
 *  +------------------------------------+
 *  | soc cmdq (512K)                    |
 *  | apu cmdq (512K)                    |
 *  | mm  cmdq (512K)                    |
 *  | gpu cmdq (512K)                    | 2MB
 *  +------------------------------------+
 *  | global ste(16kb)                   | 16KB
 *  +------------------------------------+
 *  | mem pool (32MB)                    | 32MB
 *  +------------------------------------+
 */
static paddr_t get_smmu_contig_mpool_pa(smmu_device_t *dev, unsigned int type)
{
	unsigned int index = dev->smmu_id;
	paddr_t pa = 0;

	switch (type) {
	case GET_GLOBAL_STE:
		pa = smmu_get_global_ste_pa();
		break;
	case GET_CMDQ:
		if (index < SMMU_ID_NUM)
			pa = smmu_get_cmdq_buf_pa(index);
		break;
	default:
		break;
	}
	if (!pa)
		PKVM_SMMU_MOD_PUTS("get_smmu_contig_mpool_pa fail");
	return pa;
}

static void *get_smmu_contig_mpool_va(smmu_device_t *dev, unsigned int type)
{
	unsigned int index = dev ? dev->smmu_id : SMMU_ID_NUM;
	void *va = NULL;

	switch (type) {
	case GET_GLOBAL_STE:
		va = smmu_get_global_ste();
		break;
	case GET_CMDQ:
		if (index < SMMU_ID_NUM)
			va = smmu_get_cmdq_buf(index);
		break;
	default:
		break;
	}
	if (!va)
		PKVM_SMMU_MOD_PUTS("get_smmu_contig_mpool_va fail");
	return va;
}

static void read_ste(const uint64_t *st_entry, uint64_t *data)
{
	int i;

	/*
	 * read to memory from upper double word of Stream Table entry
	 */
	for (i = STE_SIZE_DW - 1U; i >= 0; i--)
		data[i] = st_entry[i];
}

/* for smmu debug purpose, dump smmu global ste for guest */
static unsigned long smmu_ste_content_info_by_row(uint8_t smmu_type, uint32_t row,
					   uint8_t sid)
{
	unsigned int smmu_id, subsys_smmu;
	uint64_t *host_ste_base, *host_sid_addr;
	uint64_t host_ste[STE_SIZE_DW];
	smmu_device_t *smmu_dev = NULL;

	if (row >= STE_SIZE_DW) {
		PKVM_SMMU_MOD_PUTS("row is bigger than STE total row=", row);
		return INVALID_STE_ROW_BIT;
	}
	for (subsys_smmu = 0; subsys_smmu < smmu_devices_count; subsys_smmu++) {
		smmu_dev = smmu_devices[subsys_smmu];
		smmu_id = smmu_dev->smmu_id;
		if (smmu_type != smmu_id)
			continue;
		host_ste_base = (uint64_t *)smmu_dev->smmuv3->strtab_cfg.base;
		host_sid_addr = (host_ste_base + (STE_SIZE_DW * sid));
		read_ste(host_sid_addr, host_ste);
		return host_ste[row];
	}

	return INVALID_SMMU_TYPE_BIT;
}

/* for smmu debug purpose, dump smmu hw reg for guest */
static unsigned long smmu_debug_dump_reg(uint8_t smmu_type, uint32_t reg)
{
	uint32_t bit64_reg_array[] = { GERROR_IRQ_CFG0, STRTAB_BASE,
				       CMDQ_BASE,	EVENTQ_BASE,
				       EVENTQ_IRQ_CFG0, PRIQ_BASE,
				       PRIQ_IRQ_CFG0,	GATOS_SID,
				       GATOS_ADDR,	GATOS_PAR };
	unsigned int smmu_id, subsys_smmu;
	int i, array_length = ARRAY_SIZE(bit64_reg_array);

	smmu_device_t *smmu_dev = NULL;

	for (subsys_smmu = 0; subsys_smmu < smmu_devices_count; subsys_smmu++) {
		smmu_dev = smmu_devices[subsys_smmu];
		smmu_id = smmu_dev->smmu_id;

		if (smmu_type != smmu_id)
			continue;
		for (i = 0; i < array_length; i++)
			if (reg == bit64_reg_array[i])
				return (uint64_t)readq(
					smmu_dev->smmuv3->base_addr + reg);
		return (uint64_t)readl(smmu_dev->smmuv3->base_addr + reg);
	}
	return INVALID_SMMU_TYPE_BIT;
}

static void smmu_debug_dump_cmd(uint8_t smmu_type)
{
	unsigned int smmu_id, subsys_smmu;

	smmu_device_t *smmu_dev = NULL;

	for (subsys_smmu = 0; subsys_smmu < smmu_devices_count; subsys_smmu++) {
		smmu_dev = smmu_devices[subsys_smmu];
		smmu_id = smmu_dev->smmu_id;

		if (smmu_type != smmu_id)
			continue;

		print_host_some_cmds(smmu_dev);
	}
}

/*
 * 1. return smmu info to guest for debug purpose.
 * 2. the debug_parameter get debug info from guest, which layout would be like:
 *  sid         [7:0]
 *  smmu type   [9:8]
 *  reg         [18:10]
 *  ste row     [26:19]
 *  action id   [31:27]
 * 3. this parameter layout be defines at guest driver code.
 */
void mtk_smmu_host_debug(struct user_pt_regs *regs)
{
	uint8_t sid, smmu_type, action_id, ste_row;
	uint32_t reg;
	uint64_t debug_info = 0, fault_ipa, debug_parameter;

	regs->regs[0] = SMCCC_RET_SUCCESS;
	fault_ipa = regs->regs[1];
	debug_parameter = regs->regs[2];
	sid = debug_parameter & 0xff;
	smmu_type = (debug_parameter >> 8) & 0x3;
	reg = (debug_parameter >> 10) & 0x3ff;
	ste_row = (debug_parameter >> 19) & 0xff;
	action_id = (debug_parameter >> 27) & 0x1f;

	switch (action_id) {
	case HYP_SMMU_STE_DUMP:
		/* provide ste content by row */
		debug_info =
			smmu_ste_content_info_by_row(smmu_type, ste_row, sid);
		break;
	case HYP_SMMU_TF_DUMP:
		/* provide tf and permission_fault debug info */
		debug_info = smmu_s2_table_content_info(fault_ipa, sid);
		/* DVM MI register dump */
		dvm_mi_reg_debug_dump();
		break;
	case HYP_SMMU_REG_DUMP:
		/* provide smmu hw reg */
		debug_info = smmu_debug_dump_reg(smmu_type, reg);
		break;
	case HYP_SMMU_CMD_DUMP:
		PKVM_SMMU_MOD_PUTS("HYP_SMMU_CMD_DUMP cmd debug dump");
		smmu_debug_dump_cmd(smmu_type);
		break;
	default:
		debug_info = INVALID_ACTION_ID_BIT;
		break;
	}
	regs->regs[1] = debug_info;
}

static void *malloc_smmu_dev(void)
{
	if (smmu_idx_dev < SMMU_ID_NUM)
		return &smmu_dev_struct[smmu_idx_dev++];
	return NULL;
}

static void *malloc_smmuv3_driver(void)
{
	if (smmu_idx_driver < SMMU_ID_NUM)
		return &smmuv3_driver_struct[smmu_idx_driver++];
	return NULL;
}

void add_smmu_device(struct user_pt_regs *regs);
void add_smmu_device(struct user_pt_regs *regs)
{
	smmu_device_t *smmu_dev = NULL;
	u64 pfn, smmu_size;
	int ret;

	regs->regs[0] = SMCCC_RET_SUCCESS;
	smmu_dev = malloc_smmu_dev();
	if (!smmu_dev) {
		PKVM_SMMU_MOD_PUTS("add_smmu_device: smmu_dev malloc failed");
		return;
	}
	if (regs->regs[4] >= SMMU_ID_NUM) {
		PKVM_SMMU_MOD_PUTS("invalid smmu_id");
		return;
	}
	smmu_dev->smmu_id = (unsigned int)regs->regs[4];
	smmu_dev->smmuv3 = malloc_smmuv3_driver();
	if (!smmu_dev->smmuv3) {
		PKVM_SMMU_MOD_PUTS(
			"add_smmu_device: smmu_dev->smmuv3 malloc failed");
		return;
	}

	smmu_dev->reg_base_pa_addr = regs->regs[1];
	if (regs->regs[2] > UINT_MAX) {
		PKVM_SMMU_MOD_PUTS("reg_size value overflow", regs->regs[2]);
		return;
	}
	smmu_dev->reg_size = (unsigned int)(regs->regs[2] & UINT_MAX);
	if (regs->regs[3] != 0 && regs->regs[3] != 1) {
		PKVM_SMMU_MOD_PUTS("invalid dma_coherent", regs->regs[3]);
		return;
	}
	smmu_dev->dma_coherent = (unsigned int)(regs->regs[3] & UINT_MAX);
	smmu_devices[smmu_devices_count] = smmu_dev;
	if (regs->regs[5] > UINT_MAX) {
		PKVM_SMMU_MOD_PUTS("wp_reg_offset value overflow", regs->regs[5]);
		return;
	}
	smmu_dev->wp_reg_offset = (unsigned int)regs->regs[5];

	hyp_spin_lock_init(&smmu_dev->cmdq_batch_lock);
	hyp_spin_lock_init(&smmu_dev->smmuv3->cmd_queue.cmdq_issue_lock);

	pfn = smmu_dev->reg_base_pa_addr >> ONE_PAGE_OFFSET;
	smmu_size = smmu_dev->reg_size >> ONE_PAGE_OFFSET;
	ret = pkvm_smmu_ops->host_donate_hyp(pfn, smmu_size);
	if (ret) {
		PKVM_SMMU_MOD_PUTS("add_smmu_device : host_donate_hyp : fail");
		return;
	}
	smmu_dev->reg_base_va_addr =
		hyp_phys_to_virt(smmu_dev->reg_base_pa_addr);

	if (smmu_devices_count >= UINT_MAX) {
		PKVM_SMMU_MOD_PUTS("smmu_devices_count overflow");
		return;
	}
	smmu_devices_count++;
}

/* set cmdq base into real smmu cmdq hw register */
static void write_smmu_cmdq_base_addr(smmu_device_t *dev, uint64_t cmdq_regval)
{
	uint64_t cmdq_pa = 0ULL;
	struct smmuv3_driver *smmuv3 = NULL;

	smmuv3 = dev->smmuv3;
	cmdq_pa = ((uint64_t)cmdq_regval) & SMMU_CMDQ_BASE_ADDR_MASK;

	if (!dev->guest_cmdq_regval) {
		/* store guest cmdq base address setting */
		dev->guest_cmdq_regval = cmdq_regval;
		dev->guest_cmdq_pa = cmdq_pa;
		if (!smmuv3) {
			PKVM_SMMU_MOD_PUTS("alloc smmuv3 structure fail");
			return;
		}

		smmuv3->prop.cmdq_entries_log2 = MTK_SMMU_HOST_CMDQ_ENTRY;
		smmuv3->cmd_queue.prod_reg_base =
			(void *)(dev->reg_base_va_addr + CMDQ_PROD);
		smmuv3->cmd_queue.cons_reg_base =
			(void *)(dev->reg_base_va_addr + CMDQ_CONS);
		smmuv3->base_addr = (void *)dev->reg_base_va_addr;
		/* Set guest cmdq size */
		dev->guest_cmdq_entries_log2 = MTK_SMMU_GUEST_CMDQ_ENTRY;
		/* host cmdq va */
		dev->smmuv3->cmd_queue.q_base =
			get_smmu_contig_mpool_va(dev, GET_CMDQ);
		cmdq_regval =
			(cmdq_regval & MTK_SMMU_CMDQ_RA_MASK) |
			((uint64_t)get_smmu_contig_mpool_pa(dev, GET_CMDQ)) |
			(MTK_SMMU_HOST_CMDQ_ENTRY);
		writeq(cmdq_regval,
		       (void *)(dev->reg_base_va_addr + CMDQ_BASE));
	}
}

static void write_smmu_strtab_cfg_reg(smmu_device_t *dev, uint32_t guest_reg)
{
	paddr_t guest_strtab_base_pa = 0;
	struct smmuv3_driver *smmuv3 = NULL;

	if (!dev) {
		PKVM_SMMU_MOD_PUTS(
			"write_smmu_strtab_cfg_reg smmu_device_t *dev is NULL");
		return;
	}

	smmuv3 = dev->smmuv3;
	guest_strtab_base_pa = dev->guest_strtab_base_pa;

	if (!guest_strtab_base_pa) {
		PKVM_SMMU_MOD_PUTS(
			"write_smmu_strtab_cfg_reg guest_strtab_base_pa != 0");
		return;
	}
	/* Create once */
	if (dev->guest_strtab_base_pa) {
		if (!smmuv3) {
			PKVM_SMMU_MOD_PUTS("alloc smmuv3 structure fail");
			return;
		}

		smmuv3->prop.stream_n_bits =
			(MTK_SMMU_STE_SIZE_MASK & guest_reg);
		/* Write host strtab_cfg reg value */
		writel(guest_reg,
		       (void *)(dev->reg_base_va_addr + STRTAB_BASE_CFG));
	}
}

/*
 * check_ste_update_content
 * case 1: The content of STE 0 can't changed.
 * case 2: guest(Linux) only allow to change EL1 related fild, also can't not
 * overwrite valid bit of STE.
 */
static void check_ste_update_content(unsigned int sid, smmu_device_t *dev)
{
	uint64_t *host_ste_base = NULL, *guest_ste_base = NULL, *step = NULL,
		 *host_sid_addr = NULL;
	uint64_t guest_ste[STE_SIZE_DW] = { 0ULL };
	uint64_t host_ste[STE_SIZE_DW] = { 0ULL };
	uint64_t combined_ste[STE_SIZE_DW] = { 0ULL };
	uint64_t stage1_ste_mask[STE_SIZE_DW] = { 0ULL };
	int i;

	if (!dev || !dev->smmuv3) {
		PKVM_SMMU_MOD_PUTS(
			"check_ste_update_content smmu_device_t *dev or dev->smmuv3 is NULL");
		return;
	}

	if (sid > STE_ENTRY_NUM(dev->smmuv3->prop.stream_n_bits)) {
		PKVM_SMMU_MOD_PUTS("sid over expect sid numbers sid=", sid);
		return;
	} else if (sid == 0) {
		PKVM_SMMU_MOD_PUTS("WARN: sid 0 can not be changed");
		return;
	}

	stage1_ste_mask[0] = STRTAB_STE_0_V | STRTAB_STE_0_S2_CFG |
					STRTAB_STE_0_PASS_CFG;
	stage1_ste_mask[2] = STRTAB_STE_2_S2_SETTING;
	stage1_ste_mask[3] = STRTAB_STE_3_S2_SETTING;
	guest_ste_base = (uint64_t *)dev->guest_strtab_base_va;
	if (!guest_ste_base) {
		PKVM_SMMU_MOD_PUTS(
			"check_ste_update_content guest_ste_base is NULL");
		return;
	}

	host_ste_base = (uint64_t *)dev->smmuv3->strtab_cfg.base;
	if (!host_ste_base) {
		PKVM_SMMU_MOD_PUTS(
			"check_ste_update_content host_ste_base is NULL");
		return;
	}

	step = (guest_ste_base + (STE_SIZE_DW * sid));
	host_sid_addr = (host_ste_base + (STE_SIZE_DW * sid));
	/* read sid's STE info to guest ste */
	smmu_flush_dcache(step, STE_SIZE);
	read_ste(step, guest_ste);
	read_ste(host_sid_addr, host_ste);
	/* stage 2 info can't be overwrited by guest */
	for (i = STE_SIZE_DW - 1U; i >= 0; i--) {
		guest_ste[i] &= (~stage1_ste_mask[i]); /* clear s2 */
		host_ste[i] &= (stage1_ste_mask[i]); /* keep s2 */
		combined_ste[i] = host_ste[i] | guest_ste[i];
		if ((dev->smmu_id != SMMU_GPU) && i == 1) {
			/* avoid shcfg=1 incoming and overwrite AxDomain */
			if ((combined_ste[i] & (STRTAB_STE_1_SHCFG_MASK
						<< STRTAB_STE_1_SHCFG_SHIFT)) ==
			    COMPOSE(STRTAB_STE_1_SHCFG_INCOMING,
				    STRTAB_STE_1_SHCFG_SHIFT,
				    STRTAB_STE_1_SHCFG_MASK)) {
				combined_ste[i] &=
					(~(STRTAB_STE_1_SHCFG_MASK
					   << STRTAB_STE_1_SHCFG_SHIFT));
			}
		}
		if (i == 2) {
			if (dev->dma_coherent) {
				/* s2 pgtable walk coherent hint */
				if (!get_vms_data()->default_s2sh0_coherent) {
					combined_ste[i] &= (~(
						STRTAB_STE_2_S2_S2SH0_MASK
						<< STRTAB_STE_2_S2_S2SH0_SHIFT));
					combined_ste[i] |= COMPOSE(
						STRTAB_STE_2_S2_S2SH0_ISH,
						STRTAB_STE_2_S2_S2SH0_SHIFT,
						STRTAB_STE_2_S2_S2SH0_MASK);
				}
			} else {
				combined_ste[i] &=
					(~(STRTAB_STE_2_S2_S2SH0_MASK
					   << STRTAB_STE_2_S2_S2SH0_SHIFT));
				combined_ste[i] |=
					COMPOSE(STRTAB_STE_2_S2_S2SH0_NSH,
						STRTAB_STE_2_S2_S2SH0_SHIFT,
						STRTAB_STE_2_S2_S2SH0_MASK);
				//PKVM_SMMU_MOD_PUTS("s2 pgtable non-coherent");
				//PKVM_SMMU_MOD_PUTS(sid);
			}
		}
	}

	write_ste(host_sid_addr, combined_ste);
}
/* copu guest ste setting into global ste */
static void copy_ste_from_guest_to_host(smmu_device_t *dev)
{
	uint64_t ste_size;
	unsigned int sid;
	void *strtab_base_cfg_reg;
	uint32_t val;

	strtab_base_cfg_reg = dev->smmuv3->base_addr + STRTAB_BASE_CFG;

	val = (uint32_t)readl(strtab_base_cfg_reg) & MAKE_MASK(5, 0);

	if (val > 63) {
		PKVM_SMMU_MOD_PUTS("STE size shift value overflow: %u\n", val);
		ste_size = 0;
	} else {
		ste_size = 1ULL << val;
	}

	for (sid = 0; sid < ste_size; sid++)
		check_ste_update_content(sid, dev);
	dump_ste();
}

static void issue_to_protected_vm(uint64_t *guest_cmd, smmu_device_t *dev)
{
	uint64_t host_cmd[2] = { 0 };

	host_cmd[0] = (guest_cmd[0] & (~CMD_VMID_FIELD)) |
		      (PROTECTED_VMID << CMD_VMID_SHIFT);
	host_cmd[1] = guest_cmd[1];
	if (!smmuv3_issue_cmd(dev, host_cmd))
		PKVM_SMMU_MOD_PUTS("smmuv3_issue_cmd_fail id=", dev->smmu_id);
}

static bool is_valid_cmd_op(uint8_t op)
{
	if (op >= 0x50 && op <= 0xff)
		return false;
	else
		return true;
}

/*
 * check_cmd
 * case 1: invalid specific STE content.
 * case 2: invalid all STE content.
 * case 2-1: global STE only could be initiated one time.
 * case 3: this cmd is target for some vmid; thus, copy the same cmd but change
 * target vmid to other else.
 */
static bool check_cmd(uint64_t *guest_cmd, smmu_device_t *dev)
{
	unsigned int sid;
	uint8_t cmd_op;
	uint32_t strtab_base_cfg_reg_val;
	void *strtab_base_cfg_reg;

	strtab_base_cfg_reg = dev->smmuv3->base_addr + STRTAB_BASE_CFG;
	strtab_base_cfg_reg_val = (uint32_t)readl(strtab_base_cfg_reg);
	cmd_op = guest_cmd[0] & MAKE_MASK(7, 0);

	if (!is_valid_cmd_op(cmd_op))
		return ILLEGAL_CMD;

	switch (cmd_op) {
	case OP_CFGI_STE:
		if (!STE_2lvl(strtab_base_cfg_reg_val)) {
			sid = STE_SID_FIELD((*guest_cmd));
			check_ste_update_content(sid, dev);
			//dump_ste_sid(sid);
		}
		break;
	case OP_CFGI_ALL:
		if (!STE_2lvl(strtab_base_cfg_reg_val)) {
			if (ste_init_bypass_times < 1) {
				copy_ste_from_guest_to_host(dev);
				ste_init_bypass_times++;
			}
		}
		break;
	case CMDQ_OP_TLBI_NH_ASID:
		issue_to_protected_vm(guest_cmd, dev);
		break;
	case CMDQ_OP_TLBI_NH_VA:
		issue_to_protected_vm(guest_cmd, dev);
		break;
	case CMDQ_OP_RESERVED:
		PKVM_SMMU_MOD_PUTS("[Debug] Don't allow cmd 0 to be executed");
		break;
	default:
		break;
	}

	return LEGAL_CMD;
}

static void handle_guest_write_prod(u64 cmdq_prod_reg_value, smmu_device_t *dev)
{
	uint32_t new_prod_reg;
	uint32_t cur_prod_reg;
	uint32_t cur_prod_idx, new_prod_idx;
	uint32_t cmd_num, cur_wrap, new_wrap;
	uint32_t q_max_entries;
	uint32_t cmdq_entries_log2;
	uint32_t cmdq_idx_mask;
	uint32_t i;
	uint64_t *guest_cmd;
	uint64_t guest_cmd_array[2];
	uint64_t *cmdq_base;
	uint64_t offset;
	u64 time_us_0, time_us_1;

	new_prod_reg = (cmdq_prod_reg_value & ALL_1s(32));
	cur_prod_reg = dev->guest_prod_reg;
	cmdq_entries_log2 = dev->guest_cmdq_entries_log2;
	if (cmdq_entries_log2 > 31 || ALL_1s(cmdq_entries_log2) > U32_MAX) {
		PKVM_SMMU_MOD_PUTS("cmdq_entries_log2 overflow:",
				   cmdq_entries_log2);
		WARN_ON(1);
		return;
	}
	cmdq_idx_mask = (uint32_t)(ALL_1s(cmdq_entries_log2) & U32_MAX);
	new_prod_idx = new_prod_reg & cmdq_idx_mask;
	cur_prod_idx = cur_prod_reg & cmdq_idx_mask;
	/* How many commands that issued from the guest */
	q_max_entries = 1U << cmdq_entries_log2;
	new_wrap = EXTRACT(new_prod_reg, cmdq_entries_log2, WRAP_MASK);
	cur_wrap = EXTRACT(cur_prod_reg, cmdq_entries_log2, WRAP_MASK);
	if (new_wrap == cur_wrap) {
		if (new_prod_idx >= cur_prod_idx)
			cmd_num = new_prod_idx - cur_prod_idx;
		else {
			cmd_num = 0;
			PKVM_SMMU_MOD_PUTS("abnormal index [new] [cur]:",
					   (u64)new_prod_idx,
					   (u64)cur_prod_idx);
			WARN_ON(1);
		}
	} else {
		if (new_prod_idx > UINT_MAX - q_max_entries) {
			PKVM_SMMU_MOD_PUTS("cmd_num overflow:", new_prod_idx,
					   q_max_entries);
			WARN_ON(1);
			cmd_num = 0;
		} else {
			cmd_num = (new_prod_idx + q_max_entries) - cur_prod_idx;
		}
	}
	if (cmd_num > q_max_entries)
		PKVM_SMMU_MOD_PUTS("cmd_num error");

	cmdq_base = (u64 *)dev->guest_cmdq_va;
	if (!cmdq_base)
		PKVM_SMMU_MOD_PUTS("cmdq not yet map to el2");
	else {
		uint64_t cmdq_size = MTK_SMMU_CMDQ_SIZE(dev->guest_cmdq_regval);

		if (cmdq_size > UINT_MAX) {
			PKVM_SMMU_MOD_PUTS("cmdq_size overflow:", cmdq_size);
			WARN_ON(1);
			return;
		}
		smmu_flush_dcache(cmdq_base, (uint32_t)(cmdq_size & UINT_MAX));
		hyp_spin_lock(&dev->cmdq_batch_lock);
		dev->guest_prod_reg = new_prod_reg;
		for (i = 0; i < cmd_num; i++) {
			offset = CMDQ_INDEX((cur_prod_idx + i), cmdq_idx_mask) *
				 CMD_SIZE_DW;
			guest_cmd = (cmdq_base + offset);
			guest_cmd_array[0] = guest_cmd[0];
			guest_cmd_array[1] = guest_cmd[1];

			if (check_cmd(guest_cmd_array, dev)) {
				/* Change illegal cmd into sync cmd */
				construct_cmd_sync(guest_cmd_array);
				PKVM_SMMU_MOD_PUTS(
					"Change illegal cmd into sync cmd", dev->smmu_id);
			}

			if (!smmuv3_issue_cmd(dev, guest_cmd_array))
				PKVM_SMMU_MOD_PUTS("smmuv3_issue_cmd_fail", dev->smmu_id);
		}

		time_us_0 = pkvm_time_get_us();
		/* make sure that all cmds in this batch have been finished */
		if (smmuv3_rd_meets_wr_idx(dev) == true) {
			dev->guest_cons_reg = dev->guest_prod_reg;
		}

		time_us_1 = pkvm_time_get_us();
		hyp_spin_unlock(&dev->cmdq_batch_lock);
		if (time_us_1 > time_us_0 && time_us_1 - time_us_0 > SMMU_TIME_OUT_30MS) {
			PKVM_SMMU_MOD_PUTS(
				"WARN:cmd_num= id= cmdq_prod_reg_value= time=",
				cmd_num, dev->smmu_id, cmdq_prod_reg_value,
				time_us_1 - time_us_0);
			print_prod_cons(dev);
		}
	}
}

static void write_guest_strtab_base_reg(smmu_device_t *dev, uint64_t reg_val)
{
	if (!dev) {
		PKVM_SMMU_MOD_PUTS(
			"write_guest_strtab_base_reg smmu_device_t *dev is NULL");
		return;
	}

	/* Write Once Protection */
	if (!dev->guest_strtab_base_reg) {
		uint64_t guest_ste_pa = reg_val & MTK_SMMU_STE_ADDR_MASK;
		struct smmuv3_driver *smmuv3 = dev->smmuv3;
		uint64_t host_reg = 0;

		if (!smmuv3) {
			PKVM_SMMU_MOD_PUTS(
				"write_guest_strtab_base_reg smmuv3_driver *smmuv3 is NULL");
			return;
		}

		dev->guest_strtab_base_pa = guest_ste_pa;
		/* Save guest strtab_base */
		dev->guest_strtab_base_reg = reg_val;
		/* Prepare host strstab reg value */
		host_reg = get_smmu_contig_mpool_pa(dev, GET_GLOBAL_STE);
		/* keep RA flag if guest has it */
		host_reg |= reg_val & MTK_SMMU_STE_RA_MASK;
		/* Write global_ste_pa instead of guest strtab_base pa */
		writeq(host_reg, (void *)(dev->reg_base_va_addr + STRTAB_BASE));
		/* for host ste base va */
		smmuv3->base_addr = (void *)dev->reg_base_va_addr;
		smmuv3->strtab_cfg.base =
			get_smmu_contig_mpool_va(dev, GET_GLOBAL_STE);
	} else {
		PKVM_SMMU_MOD_PUTS(
			"WARN: ste base only allow write once only!!");
	}
}

static void guest_set_cr0_value(smmu_device_t *dev, uint32_t guest_reg)
{
	uint32_t guest_cr0_val = 0U, host_cr0_val = 0U, combine_cr0_val = 0U,
		 en_bit_mask = 0U;

	if (!dev) {
		PKVM_SMMU_MOD_PUTS(
			"guest_set_cr0_value smmu_device_t *dev is NULL");
		return;
	}

	guest_cr0_val = guest_reg;
	host_cr0_val = (uint32_t)readl((void *)(dev->reg_base_va_addr + CR0));
	en_bit_mask = CMDQ_EN | EVTQ_EN | PRIQ_EN | SMMU_EN;
	/* store guest expect value into smmu_device structure */
	dev->guest_cr0_regval = guest_cr0_val;
	/* enable bit only allow enable setting by guest */
	combine_cr0_val = (en_bit_mask & host_cr0_val) | guest_cr0_val;
	writel(combine_cr0_val, (void *)(dev->reg_base_va_addr + CR0));
}

/*
 * Record CR2 value. Therefore, Skip checking register value
 * when broadcast TLBI.
 */
static void guest_set_cr2_value(smmu_device_t *dev, uint32_t guest_reg)
{
	/* Store CR2 value into smmu device structure and set it into hw register */
	dev->cr2_value = guest_reg;
	writel(guest_reg, (void *)(dev->reg_base_va_addr + CR2_REG));
}

static int mmio_write(struct user_pt_regs *regs, smmu_device_t *smmu_dev,
		      u64 esr, size_t reg_offset)
{
	void *reg_address_va;
	int reg, is_64;
	unsigned long reg_val;

	is_64 = (esr & ESR_ELx_SF) >> ESR_ELx_SF_SHIFT;
	reg = (esr & ESR_ELx_SRT_MASK) >> ESR_ELx_SRT_SHIFT;
	reg_address_va = (void *)(smmu_dev->reg_base_va_addr + reg_offset);

	if (reg < ARRAY_SIZE(regs->regs))
		reg_val = (unsigned long)regs->regs[reg];
	else {
		PKVM_SMMU_MOD_PUTS("write: reg index out of bounds", reg);
		return -EINVAL;
	}
	/* 64 bit access */
	if (reg_offset == CMDQ_BASE)
		write_smmu_cmdq_base_addr(smmu_dev, reg_val);
	else if (reg_offset == STRTAB_BASE)
		/* Guest write - strtab_base */
		write_guest_strtab_base_reg(smmu_dev, reg_val);
	/* 32 bit access */
	else if (reg_offset == CMDQ_PROD)
		handle_guest_write_prod(reg_val, smmu_dev);
	else if (reg_offset == CR0) {
		if (reg_val > UINT_MAX) {
			PKVM_SMMU_MOD_PUTS("CR0 reg value overflow");
			return -EINVAL;
		}
		guest_set_cr0_value(smmu_dev, (uint32_t)reg_val);
	} else if (reg_offset == CR2_REG) {
		if (reg_val > UINT_MAX) {
			PKVM_SMMU_MOD_PUTS("CR2 reg value overflow");
			return -EINVAL;
		}
		guest_set_cr2_value(smmu_dev, (uint32_t)reg_val);
	} else if (reg_offset == STRTAB_BASE_CFG) {
		if (!STE_2lvl(reg_val)) {
			/* Guest write - strtab_base_cfg */
			write_smmu_strtab_cfg_reg(smmu_dev, reg_val);
		} else
			writel((u32)reg_val, reg_address_va);
	} else if (reg_offset >= 0x8000 && reg_offset < 0xC000) {
		PKVM_SMMU_MOD_PUTS("invalid write smmu reg", reg_offset);
		return -EINVAL;
	} else if (reg_offset % sizeof(u64) || !is_64) {
		/* if reg_offset % 8-byte !=0 default 32 bit access to avoid unaligned access */
		writel((u32)reg_val, reg_address_va);
	} else
		writeq(reg_val, reg_address_va);

	return 0;
}

/* guest_read_idr1
 * 1. Overwrite sid_bits number to 8, so SMMU use linear STE.
 * 2. Set guest cmdq size(512KB) smaller than host cmdq(1MB).
 */
static uint32_t guest_read_idr1(void *idr1_reg)
{
	uint32_t host_idr1, guest_idr1;

	host_idr1 = readl(idr1_reg);
	guest_idr1 = ((((host_idr1 & ~MAKE_MASK(5, 0)) | STE_ENTRY_256) &
		       ~MAKE_MASK(25, 21)) |
		      (MTK_SMMU_GUEST_CMDQ_ENTRY << 21)) &
		     0xFFFFFFFFU;
	return guest_idr1;
}
/*
 * MTK: don't retry, if cr0ack is not acked, return only.
 * let linux kernel do retry.
 */
static void cr0_reg_polling(smmu_device_t *dev)
{
	bool ack = false;

	if (((uint32_t)readl((void *)(dev->reg_base_va_addr) + CR0)) ==
	    ((uint32_t)readl((void *)(dev->reg_base_va_addr) + CR0ACK)))
		ack = true;
	/* if hw cr0 register sync, then update sw guset_cr0ack value */
	if (ack)
		/* simulate hw cr0ack ack case */
		dev->guest_cr0ack_regval = dev->guest_cr0_regval;
}

static int mmio_read(struct user_pt_regs *regs, smmu_device_t *smmu_dev,
		     u64 esr, size_t reg_offset)
{
	void *reg_address_va;
	u64 read_reg_64;
	int reg, is_64;

	is_64 = (esr & ESR_ELx_SF) >> ESR_ELx_SF_SHIFT;
	reg = (esr & ESR_ELx_SRT_MASK) >> ESR_ELx_SRT_SHIFT;

	reg_address_va = (void *)(smmu_dev->reg_base_va_addr + reg_offset);

	/* 64 bit access */
	if (reg_offset == CMDQ_BASE)
		read_reg_64 = smmu_dev->guest_cmdq_regval;
	else if (reg_offset == STRTAB_BASE)
		read_reg_64 = smmu_dev->guest_strtab_base_reg;
	/* 32 bit access */
	else if (reg_offset == IDR1)
		read_reg_64 = (u32)guest_read_idr1(reg_address_va);
	else if (reg_offset == CR0ACK) {
		cr0_reg_polling(smmu_dev);
		read_reg_64 = smmu_dev->guest_cr0ack_regval & 0xFFFFFFFFUL;
	} else if (reg_offset == CR0)
		read_reg_64 = smmu_dev->guest_cr0_regval;
	else if (reg_offset == CMDQ_PROD) {
		hyp_spin_lock(&smmu_dev->cmdq_batch_lock);
		read_reg_64 = (u32)smmu_dev->guest_prod_reg;
		hyp_spin_unlock(&smmu_dev->cmdq_batch_lock);
	} else if (reg_offset == CMDQ_CONS) {
		hyp_spin_lock(&smmu_dev->cmdq_batch_lock);
		read_reg_64 = (u32)smmu_dev->guest_cons_reg;
		hyp_spin_unlock(&smmu_dev->cmdq_batch_lock);
	} else if (reg_offset % sizeof(u64) || !is_64) {
		/* if reg_offset % 8-byte !=0 default 32 bit access to avoid unaligned access */
		read_reg_64 = (u32)readl(reg_address_va);
	} else
		read_reg_64 = readq(reg_address_va);
	if (reg < ARRAY_SIZE(regs->regs))
		regs->regs[reg] = read_reg_64;
	else
		PKVM_SMMU_MOD_PUTS("read: reg index out of bounds", reg);

	return 0;
}

/* according address to justify the address is belonged in which subsys smmu */
static smmu_device_t *get_smmu_dev_from_addr(u64 addr)
{
	unsigned long reg_base;
	unsigned int reg_size, subsys_smmu;

	smmu_device_t *smmu_dev = NULL;

	for (subsys_smmu = 0; subsys_smmu < smmu_devices_count; subsys_smmu++) {
		smmu_dev = smmu_devices[subsys_smmu];
		reg_base = smmu_dev->reg_base_pa_addr;
		reg_size = smmu_dev->reg_size;
		if (reg_size > (ULONG_MAX - reg_base)) {
			PKVM_SMMU_MOD_PUTS("invalid reg_size=", reg_size);
			continue;
		}
		if ((reg_base <= addr) && (addr < (reg_base + reg_size)))
			return smmu_dev;
	}
	return NULL;
}

void dvm_mi_reg_mapping(struct user_pt_regs *regs)
{
	unsigned long reg_base_address = regs->regs[1];
	unsigned long reg_size = regs->regs[2];
	unsigned long private_mappings_va = 0UL;
	int ret = 0;

	regs->regs[0] = SMCCC_RET_SUCCESS;
	ret = pkvm_smmu_ops->create_private_mapping(reg_base_address,
						    (size_t)reg_size,
						    PAGE_HYP_DEVICE,
						    &private_mappings_va);
	if (!ret) {
		PKVM_SMMU_MOD_PUTS("dvm_mi_reg_mapping success");
		dvm_mi_va_base = (void *)private_mappings_va;
	}
}

static bool is_valid_sid(unsigned long sid)
{
	return (sid < SID_CNT) ? true : false;
}

void setup_vm(struct user_pt_regs *regs)
{
	struct smmu_hyp_vms *smmu_hyp;
	struct smmu_vm *vm;
	unsigned long ops, sid, map_mode, granule;
	unsigned long mem_base, mem_size;
	uint16_t vmid;

	ops = regs->regs[1];
	regs->regs[0] = SMCCC_RET_SUCCESS;

	switch (ops) {
	case DEFAULT_VMID:
		smmu_hyp = get_vms_data();
		if (regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		smmu_hyp->default_vmid = vmid;
		break;
	case VM_NO_MAP_MBLOCK:
		mem_base = regs->regs[2];
		mem_size = regs->regs[3];
		add_to_nomap_region(mem_base, mem_size);
		break;
	case S2_BYPASS_SID:
		smmu_hyp = get_vms_data();
		sid = regs->regs[2];
		if (is_valid_sid(sid))
			smmu_hyp->s2_bypass_sid[sid] = 1;
		else
			PKVM_SMMU_MOD_PUTS("sid is invalid");
		break;
	case VMID:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else
			vm->vmid = vmid;
		break;
	case SID:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		sid = regs->regs[3];
		if (sid >= SID_CNT) {
			PKVM_SMMU_MOD_PUTS("sid value overflow", sid);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else {
			vm->sids[vm->sid_num] = (uint16_t)sid;
			vm->sid_num++;
		}
		break;
	case IDENTITY_MAP_MODE:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else {
			map_mode = regs->regs[3];
			if (map_mode > MM_MODE_VALID_MASK) {
				PKVM_SMMU_MOD_PUTS(
					"identity_map_mode value overflow");
				regs->regs[0] =
					(u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			} else {
				vm->identity_map_mode = (uint8_t)map_mode;
			}
		}
		break;
	case IDENTITY_MAP:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		mem_base = regs->regs[3];
		mem_size = regs->regs[4];
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else {
			add_to_map_region(vm, mem_base, mem_size);
			vm->vm_ipa_range.base = mem_base;
			vm->vm_ipa_range.size = mem_size;
		}
		break;
	case IDENTITY_MAP_MBLOCK:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		mem_base = regs->regs[3];
		mem_size = regs->regs[4];
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else
			add_to_map_region(vm, mem_base, mem_size);
		break;
	case IDENTITY_UNMAP:
	case IDENTITY_UNMAP_MBLOCK:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		mem_base = regs->regs[3];
		mem_size = regs->regs[4];
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else
			add_to_unmap_region(vm, mem_base, mem_size);
		break;
	case IDENTITY_MAP_MBLOCK_EXCLUSIVE:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		mem_base = regs->regs[3];
		mem_size = regs->regs[4];
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else {
			add_to_exclusive_map_region(vm->vmid, mem_base,
						    mem_size,
						    vm->identity_map_mode);
		}
		break;
	case IPA_GRANULE:
		if (regs->regs[2] > U16_MAX || regs->regs[2] >= VMID_MAX) {
			PKVM_SMMU_MOD_PUTS("vmid value overflow",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			break;
		}
		vmid = (uint16_t)regs->regs[2];
		granule = regs->regs[3];
		vm = get_vm(vmid);
		if (vm == NULL)
			PKVM_SMMU_MOD_PUTS("no vm found");
		else {
			if (granule >= IPA_GRAN_MAX) {
				PKVM_SMMU_MOD_PUTS(
					"ipa_granule value overflow");
				regs->regs[0] =
					(u64)(s64)SMCCC_RET_INVALID_PARAMETER;
			} else
				vm->ipa_granule = (uint8_t)granule;
		}
		break;
	case DEFAULT_S2SH0_COH:
		smmu_hyp = get_vms_data();
		if (regs->regs[2] != 0 && regs->regs[2] != 1) {
			PKVM_SMMU_MOD_PUTS("invalid default_s2sh0_coherent",
					   regs->regs[2]);
			regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
		} else
			smmu_hyp->default_s2sh0_coherent =
				(uint8_t)(regs->regs[2] & 0xFF);
		break;
	default:
		break;
	}
}

void mtk_iommu_init_start(struct user_pt_regs *regs)
{
	struct mpt in_mpt;
	u64 *smpt = NULL;
	unsigned long pa = 0UL;
	unsigned int i = 0U;
	int ret = 0;
	void *pglist_pa = NULL;
	uint64_t pglist_pfn = 0ULL;
	void *pmm_page = NULL;

	regs->regs[0] = SMCCC_RET_SUCCESS;
	pglist_pfn = regs->regs[1];
	/* Get smmu debug mode */
	if (regs->regs[2] != 0 && regs->regs[2] != 1) {
		PKVM_SMMU_MOD_PUTS("invalid smmu_debug_mode", regs->regs[2]);
		regs->regs[0] = (u64)(s64)SMCCC_RET_INVALID_PARAMETER;
		return;
	}
	smmu_debug_mode = (uint32_t)regs->regs[2];

	hyp_spin_lock_init(&hw_dvm_lock);

	if (!share_memory_to_hyp(pglist_pfn << ONE_PAGE_OFFSET, ONE_PAGE_SIZE)) {
		PKVM_SMMU_MOD_PUTS("mtk_iommu_init : share fail");
		goto error;
	}

	pglist_pa = (void *)(pglist_pfn << ONE_PAGE_OFFSET);
	pmm_page = (void *)hyp_phys_to_virt((phys_addr_t)pglist_pa);

	if (pmm_page)
		memcpy(&in_mpt, pmm_page, sizeof(in_mpt));
	else {
		PKVM_SMMU_MOD_PUTS("init_start no pmm_page va");
		goto error;
	}

	if (in_mpt.mem_block_num > IOMMU_DRIVER_MEM_PFN_MAX) {
		PKVM_SMMU_MOD_PUTS("init_start: invalid mem_block_num",
				   in_mpt.mem_block_num,
				   IOMMU_DRIVER_MEM_PFN_MAX);
		goto error;
	}

	/* donate smmu mpool memory to hypervisor */
	for (i = 0; i < in_mpt.mem_block_num; i++) {
		smpt = kern_hyp_va(in_mpt.fmpt[i].smpt);
		pa = hyp_virt_to_phys(smpt);
		ret = __pkvm_host_donate_hyp(pa >> PAGE_SHIFT, (1ULL << in_mpt.fmpt[i].mem_order));
		if (ret || in_mpt.fmpt[i].mem_order > MAX_PAGE_ORDER) {
			PKVM_SMMU_MOD_PUTS(
				"mtk_iommu_init : host_donate_hyp fail");
			goto error;
		} else {
			hyp_mpool.fmpt[i].smpt = smpt;
			hyp_mpool.fmpt[i].mem_order = in_mpt.fmpt[i].mem_order;
		}
	}

	if (!unshare_memory_from_hyp(pglist_pfn << ONE_PAGE_OFFSET, ONE_PAGE_SIZE))
		PKVM_SMMU_MOD_PUTS("mtk_iommu_init : unshare fail");

	/* mpool init */
	smmu_map_mpool();
	/* add memory into mpool */
	for (i = 0; i < in_mpt.mem_block_num; i++) {
		if (hyp_mpool.fmpt[i].smpt &&
		    hyp_mpool.fmpt[i].mem_order <= MAX_PAGE_ORDER) {
			add_mem_to_mpool(hyp_mpool.fmpt[i].smpt,
					 (1ULL << hyp_mpool.fmpt[i].mem_order) *
						 SZ_4KB);
			/* To prevent IO masters are able to access smmu mpool memory */
			add_to_nomap_region(
				hyp_virt_to_phys(hyp_mpool.fmpt[i].smpt),
				(1ULL << hyp_mpool.fmpt[i].mem_order) * SZ_4KB);
		} else {
			PKVM_SMMU_MOD_PUTS(
				"mtk_iommu_init: start smpt is NULL || order",
				hyp_mpool.fmpt[i].mem_order);
		}
	}
	/* malloc init */
	ret = malloc_init((struct pkvm_module_ops *)pkvm_smmu_ops);
	if (ret) {
		PKVM_SMMU_MOD_PUTS("mtk_iommu_init: malloc init fail");
		goto error;
	}
	regs->regs[1] = ret;
	return;

error:
	if (pmm_page) {
		u32 cleanup_blocks =
			(in_mpt.mem_block_num > IOMMU_DRIVER_MEM_PFN_MAX) ?
				IOMMU_DRIVER_MEM_PFN_MAX :
				in_mpt.mem_block_num;
		for (i = 0; i < cleanup_blocks; i++) {
			smpt = kern_hyp_va(in_mpt.fmpt[i].smpt);
			pa = hyp_virt_to_phys(smpt);
			if (pa) {
				ret = __pkvm_hyp_donate_host(
					pa >> PAGE_SHIFT,
					(1ULL << in_mpt.fmpt[i].mem_order));
				if (ret)
					PKVM_SMMU_MOD_PUTS(
						"init: hyp_donate_host fail");
			}
		}
		if (!unshare_memory_from_hyp(pglist_pfn << ONE_PAGE_OFFSET,
					     ONE_PAGE_SIZE))
			PKVM_SMMU_MOD_PUTS("mtk_iommu_init: unshare fail");
	}
	regs->regs[1] = ret;
}

void mtk_iommu_init_smmu_mem(struct user_pt_regs *regs)
{
	regs->regs[0] = SMCCC_RET_SUCCESS;

	/* 3 phase for partial initial to avoid long stall in el2 */
	if (mem_init_phase < 3) {
		smmu_mem_init(mem_init_phase);
		mem_init_phase++;
	}
	regs->regs[1] = 0;
}

void mtk_iommu_init_end(struct user_pt_regs *regs)
{
	struct mpt in_mpt;
	unsigned int i = 0U;
	int ret = 0;
	void *pglist_pa = NULL;
	uint64_t pglist_pfn = 0ULL;
	void *pmm_page = NULL;
	uint32_t flush_size;

	regs->regs[0] = SMCCC_RET_SUCCESS;
	pglist_pfn = regs->regs[1];

	if (!share_memory_to_hyp(pglist_pfn << ONE_PAGE_OFFSET,
				 ONE_PAGE_SIZE)) {
		PKVM_SMMU_MOD_PUTS("mtk_iommu_init: share fail");
		goto error;
	}
	pglist_pa = (void *)(pglist_pfn << ONE_PAGE_OFFSET);
	pmm_page = (void *)hyp_phys_to_virt((phys_addr_t)pglist_pa);

	if (pmm_page)
		memcpy(&in_mpt, pmm_page, sizeof(in_mpt));
	else {
		PKVM_SMMU_MOD_PUTS("init_end no pmm_page va");
		goto error;
	}

	if (in_mpt.mem_block_num > IOMMU_DRIVER_MEM_PFN_MAX) {
		PKVM_SMMU_MOD_PUTS("init_end: invalid mem_block_num",
				   in_mpt.mem_block_num,
				   IOMMU_DRIVER_MEM_PFN_MAX);
		goto error;
	}

	/* flush all mpool memory */
	for (i = 0; i < in_mpt.mem_block_num; i++) {
		if (hyp_mpool.fmpt[i].smpt &&
		    hyp_mpool.fmpt[i].mem_order <= MAX_PAGE_ORDER) {
			flush_size =
				(1U << hyp_mpool.fmpt[i].mem_order) *
				(uint32_t)SZ_4KB;
			smmu_flush_dcache(hyp_mpool.fmpt[i].smpt, flush_size);
		} else {
			PKVM_SMMU_MOD_PUTS(
				"mtk_iommu_init: end smpt is NULL || order",
				hyp_mpool.fmpt[i].mem_order);
		}
	}
	if (!unshare_memory_from_hyp(pglist_pfn << ONE_PAGE_OFFSET,
				     ONE_PAGE_SIZE))
		PKVM_SMMU_MOD_PUTS("init_end: unshare fail");
	smmu_dump_all_vm_stage2();
error:
	regs->regs[1] = ret;
}

static bool mtk_iommu_host_dabt_handler(struct user_pt_regs *regs, u64 esr,
				       u64 addr)
{
	smmu_device_t *smmu_dev;
	bool is_write;
	unsigned int isv_valid;
	size_t off;
	u64 far;

	far = read_sysreg_el2(SYS_FAR);
	addr |= far & FAR_MASK;

	smmu_dev = get_smmu_dev_from_addr(addr);
	if (!smmu_dev)
		return false;

	if (addr < smmu_dev->reg_base_pa_addr) {
		PKVM_SMMU_MOD_PUTS("invalid addr for smmu device");
		return false;
	}

	is_write = esr & ESR_ELx_WNR;
	isv_valid = (esr & ESR_ELx_ISV) >> ESR_ELx_ISV_SHIFT;
	off = addr - smmu_dev->reg_base_pa_addr;

	if (!isv_valid) {
		PKVM_SMMU_MOD_PUTS("abnormal esr_el2, read_sysreg_el2=", esr,
				   read_sysreg_el2(SYS_ESR));
	}

	if (is_write)
		mmio_write(regs, smmu_dev, esr, off);
	else
		mmio_read(regs, smmu_dev, esr, off);

	return true;
}

static int mtk_smmu_init(pkvm_handle_t drv_id)
{
	return 0;
}

/*static struct kvm_hyp_iommu *mtk_smmu_id_to_iommu(pkvm_handle_t smmu_id)*/
/*{*/
	/*return 0;*/
/*}*/

static int mtk_smmu_alloc_domain(pkvm_handle_t iommu_id, struct kvm_hyp_iommu_domain *domain, int type)
{
	return 0;
}

static void mtk_smmu_free_domain(struct kvm_hyp_iommu_domain *domain)
{
}

static int mtk_smmu_attach_dev(pkvm_handle_t iommu, struct kvm_hyp_iommu_domain *domain,
			  pkvm_handle_t dev, u32 pasid, u32 pasid_bits, unsigned long flags)
{
	return 0;
}

static int mtk_smmu_detach_dev(pkvm_handle_t iommu, struct kvm_hyp_iommu_domain *domain,
			  pkvm_handle_t dev, u32 pasid)
{
	return 0;
}

static bool mtk_smmu_dabt_handler(struct user_pt_regs *regs, u64 esr, u64 addr)
{
	return mtk_iommu_host_dabt_handler(regs, esr, addr);
}

/*int mtk_smmu_suspend(struct kvm_hyp_iommu *iommu)*/
/*{*/
	/*return 0;*/
/*}*/

/*int mtk_smmu_resume(struct kvm_hyp_iommu *iommu)*/
/*{*/
	/*return 0;*/
/*}*/

static void mtk_smmu_iotlb_sync(struct kvm_hyp_iommu_domain *domain,
			    struct iommu_iotlb_gather *gather)
{
}
/* Checking idmap range is in the range of vm's ipa range, otherwise return false */
static bool kvm_iommu_idmap_range_check(phys_addr_t start, phys_addr_t end,
				 unsigned int vmid)
{
	struct smmu_vm *vm;

	if (vmid >= VMID_MAX) {
		PKVM_SMMU_MOD_PUTS("vmid value overflow", vmid);
		return false;
	}

	vm = get_vm((uint16_t)vmid);
	if (!vm) {
		PKVM_SMMU_MOD_PUTS("idmap_range_check no vm vmid=", vmid);
		return false;
	}

	return	address_vm_range_check(vm, start, end);
}
/* According to snapshot status, change protected VM permission mapping */
static bool snapshot_done;

static int mtk_smmu_host_stage2_idmap(
				       phys_addr_t start, phys_addr_t end,
				       int prot)
{
	phys_addr_t paddr;
	uint32_t size;
	phys_addr_t range_size;

	if (end < start) {
		PKVM_SMMU_MOD_PUTS("invalid range: end < start");
		return -EINVAL;
	}

	paddr = start;
	range_size = end - start;
	if (range_size > UINT_MAX) {
		PKVM_SMMU_MOD_PUTS("range size overflow");
		return -EINVAL;
	}
	size = (uint32_t)range_size;

	if ((kvm_iommu_idmap_range_check(start, end, 0) == false) ||
	    (kvm_iommu_idmap_range_check(start, end, 1) == false))
		return 0;

	hyp_spin_lock(&smmu_all_vm_lock);
	smmu_lazy_free();

	if (!prot) {
		/* unmap vm */
		smmu_vm_unmap(0, paddr, size);
	} else {
		/* return page */
		if ((prot & KVM_PGTABLE_PROT_R) ||
		    (prot & KVM_PGTABLE_PROT_W)) {
			smmu_vm_map(0, paddr, size,
				    MM_MODE_R | MM_MODE_W | MM_MODE_X);
		}
	}

	hyp_spin_unlock(&smmu_all_vm_lock);
	return 0;
}

static void mtk_smmu_host_stage2_idmap_complete(bool map)
{
	if (!map) {
		hyp_spin_lock(&smmu_all_vm_lock);
		if (idmap_defrag_counter % IDMAP_DEFRAG_THRESHOLD == 0)
			smmu_vm_defragment(0);
		mtk_smmu_sync();
		if (idmap_defrag_counter % IDMAP_DEFRAG_THRESHOLD == 0)
			smmu_lazy_free();
		idmap_defrag_counter++;
		hyp_spin_unlock(&smmu_all_vm_lock);
	}
}

void smmu_finalize(struct user_pt_regs *regs)
{
	int ret = 0;

	//ret = kvm_iommu_snapshot_host_stage2();
	regs->regs[0] = ret;
	snapshot_done = true;
}

struct kvm_iommu_ops smmu_ops = {
	.init				= mtk_smmu_init,
	/*.get_iommu_by_id		= mtk_smmu_id_to_iommu,*/
	.alloc_domain			= mtk_smmu_alloc_domain,
	.free_domain			= mtk_smmu_free_domain,
	.attach_dev			= mtk_smmu_attach_dev,
	.detach_dev			= mtk_smmu_detach_dev,
	.dabt_handler			= mtk_smmu_dabt_handler,
	/*.suspend			= mtk_smmu_suspend,*/
	/*.resume				= mtk_smmu_resume,*/
	.iotlb_sync			= mtk_smmu_iotlb_sync,
	.host_stage2_idmap		= mtk_smmu_host_stage2_idmap,
	.host_stage2_idmap_complete     = mtk_smmu_host_stage2_idmap_complete,
};

int smmu_hyp_init(const struct pkvm_module_ops *ops)
{
	int ret;

	pkvm_smmu_ops = ops;

	ret = register_hyp_pmm_hal();
	if (ret)
		PKVM_SMMU_MOD_PUTS("SMMU: register pmm hal failed");

	return ret;
}
