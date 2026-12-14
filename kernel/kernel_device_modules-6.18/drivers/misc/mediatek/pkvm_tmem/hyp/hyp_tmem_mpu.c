// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2023 MediaTek Inc.
 */

#include <asm/kvm_pkvm_module.h>
#include <linux/arm-smccc.h>

#include <include/export.h>
#include "hyp_tmem_mpu.h"
#include "pkvm_tmem_hyp.h"
#include "whitelist_range.h"

#ifdef memset
#undef memset
#endif

void *memset(void *dst, int c, size_t count)
{
	return CALL_FROM_OPS(memset, dst, c, count);
}

/* record for MPU addr/size */
struct mpu_record {
	uint64_t addr;
	uint64_t size;
};

static struct mpu_record pkvm_mpu_rec[MPU_REQ_ORIGIN_EL2_ZONE_MAX];

static inline bool is_zone_valid(uint32_t mpu_zone)
{
	return (mpu_zone < MPU_REQ_ORIGIN_EL2_ZONE_MAX);
}

static uint32_t get_zone_info(uint32_t mpu_zone, uint32_t op)
{
	uint32_t zone_info;

	zone_info = (op & 0x0000FFFF);
	zone_info |= ((mpu_zone & 0x0000FFFF) << 16);

	return zone_info;
}

static uint32_t sip_smc_mpu_request(uint32_t zone,
		uint64_t pa, uint64_t sz, bool is_set)
{
	u64 enc_pa = pa >> PLATFORM_MPU_ALIGN_BITS;
	uint32_t zone_info = get_zone_info(zone, (is_set) ? 1 : 0);
	struct arm_smccc_res smc_res;

	arm_smccc_1_1_smc(MTK_SIP_HYP_MPU_PERM_SET_AARCH64, enc_pa, sz, zone_info,
				0, 0, 0, 0, &smc_res);

	return smc_res.a0 & 0xffffffff;
}

static uint64_t platform_mpu_op(uint32_t mpu_zone, uint64_t addr, uint64_t size,
				bool is_set, const struct pkvm_module_ops *tmem_ops)
{
	uint32_t rc;

	if (!is_zone_valid(mpu_zone)) {
		MOD_PUTS_V2("invalid zone id");
		return MPU_ERROR_INVALID_ZONE;
	}

	rc = sip_smc_mpu_request(mpu_zone, addr, size, is_set);
	if (rc) {
		MOD_PUTS_V2("failed to sip_smc_mpu_request");
		return MPU_ERROR_PERM_SET_SMC_FAIL;
	}

	return MPU_SUCCESS;
}

static uint64_t platform_mpu_set(uint32_t mpu_zone, uint64_t addr, uint64_t size,
				const struct pkvm_module_ops *tmem_ops)
{
	return platform_mpu_op(mpu_zone, addr, size, true, tmem_ops);
}

static uint64_t platform_mpu_clr(uint32_t mpu_zone, uint64_t addr, uint64_t size,
				const struct pkvm_module_ops *tmem_ops)
{
	return platform_mpu_op(mpu_zone, addr, size, false, tmem_ops);
}

static u8 get_attr(enum MPU_REQ_ORIGIN_ZONE_ID zone_id)
{
	u8 attr = 0;

	if (zone_id == MPU_REQ_ORIGIN_EL2_ZONE_PROT)
		attr = 10;
	if (zone_id == MPU_REQ_ORIGIN_EL2_ZONE_SVP)
		attr = 9;
	if (zone_id == MPU_REQ_ORIGIN_EL2_ZONE_WFD)
		attr = 11;
	if (zone_id == MPU_REQ_ORIGIN_EL2_ZONE_TUI)
		attr = 0;

	return attr;
}

static int PKVM_MPU_ShareMemProtRequest(enum MPU_REQ_ORIGIN_ZONE_ID zone_id,
					uint64_t addr, uint64_t size, bool is_enable,
					const char *dbg_tag, const struct pkvm_module_ops *tmem_ops)
{
	uint64_t rc;
	struct mpu_record *rec = &pkvm_mpu_rec[zone_id];

	if (is_enable) {
		/* PMM: secure range */
		hyp_pmm_secure_range(addr, size, get_attr(zone_id));

		MOD_PUTS_V2("pkvm_tmem: platform_mpu_set");
		rc = platform_mpu_set(zone_id, addr, size, tmem_ops);
		if (rc) {
			MOD_PUTS_V2("failed to Enable MPU protection");
			return (int)(TZ_RESULT_ERROR_GENERIC & 0xffffffff);
		}
	} else {
		MOD_PUTS_V2("pkvm_tmem: platform_mpu_clr");
		rc = platform_mpu_clr(zone_id, rec->addr, rec->size, tmem_ops);
		if (rc) {
			/* PMM: unsecure range */
			hyp_pmm_unsecure_range(rec->addr, rec->size, 0);

			MOD_PUTS_V2("failed to Disable MPU protection");
			return (int)(TZ_RESULT_ERROR_GENERIC & 0xffffffff);
		}

		/* PMM: unsecure range */
		hyp_pmm_unsecure_range(rec->addr, rec->size, 0);
	}

	if (is_enable) {
		rec->addr = addr;
		rec->size = size;
	}

	return (int)(TZ_RESULT_SUCCESS & 0xffffffff);
}

int enable_region_protection(u64 region_id, u64 addr, u64 size,
				const struct pkvm_module_ops *tmem_ops)
{
	int ret;

	switch (region_id) {
	case MPU_REQ_ORIGIN_EL2_ZONE_PROT:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_PROT,
				addr, size, true, "PKVM-PROT", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_SVP:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_SVP,
				addr, size, true, "PKVM-SVP", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_WFD:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_WFD,
				addr, size, true, "PKVM-WFD", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_TUI:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_TUI,
				addr, size, true, "PKVM-TUI", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_DEBUG:
		ret = whitelist_range_cpus2_prot(addr, true);
		break;
	default:
		MOD_PUTS_V2("wrong region_id. cannot enable MPU prot");
		return (int)(TZ_RESULT_ERROR_GENERIC & 0xffffffff);
	}

	return ret;
}

int disable_region_protection(u64 region_id, u64 arg,
				const struct pkvm_module_ops *tmem_ops)
{
	int ret;

	switch (region_id) {
	case MPU_REQ_ORIGIN_EL2_ZONE_PROT:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_PROT,
				0, 0, false, "PKVM-PROT", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_SVP:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_SVP,
				0, 0, false, "PKVM-SVP", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_WFD:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_WFD,
				0, 0, false, "PKVM-WFD", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_TUI:
		ret = PKVM_MPU_ShareMemProtRequest(MPU_REQ_ORIGIN_EL2_ZONE_TUI,
				0, 0, false, "PKVM-TUI", tmem_ops);
		break;
	case MPU_REQ_ORIGIN_EL2_ZONE_DEBUG:
		ret = whitelist_range_cpus2_prot(arg, false);
		break;
	default:
		MOD_PUTS_V2("wrong region_id. cannot enable MPU prot.");
		return (int)(TZ_RESULT_ERROR_GENERIC & 0xffffffff);
	}

	return ret;
}
