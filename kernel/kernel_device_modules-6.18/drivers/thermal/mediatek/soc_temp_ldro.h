/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __MTK_SOC_TEMP_LDRO_H__
#define __MTK_SOC_TEMP_LDRO_H__
/*==================================================
 * Definition or macro function
 *==================================================
 */

#define REBOOT_REG_USED_BIT (13)

struct power_domain {
	//void __iomem *base;	/* LVTS base addresses */
	unsigned int irq_num;	/* LDRO interrupt numbers */
	//struct reset_control *reset;
};

struct ldro_data {
	struct device *dev;
	unsigned int num_domain;
	struct power_domain *domain;
	bool mcu_sensor_id_remap;
	int log_type; // 0: 2 cpu basic info, 1: 1 cpu more info
	// cpu basic info: sram_225 -- reboot core
	//		   sram_226 -- capture, tso, capture, tso
	//		   sram_227 -- reboot ldro selection, reboot ldro selection
	// cpu more info: sram_225 -- reboot core, reboot ldro selection
	//		  sram_226 -- capture, tso
	//		  sram_227 -- reboot ldro temp, 2 surrounding ldro temp
	int surrounding[REBOOT_REG_USED_BIT][3]; // reboot sensor is in around_ldro[][0]
	int surrounding_b0[REBOOT_REG_USED_BIT][3]; // reboot sensor is in around_ldro[][0]
	//int brisket_ver;
	int CttRebootTempCapture_offset;
	int CttTargetScaleOut_offset;
	int CttTargetScaleOut_bit_offset;
	int TmOutSel_offset;
	int TmOutSel_bit_offset;
	int TmOut_offset;
	int TmOutTemp_mask;
	int TmOutTemp_bit_offset;
	int TmOutAlive_bit_offset;
	int TmTempValid_offset;
	int TmTempValid_mask;
	int CttRebootTempSel_offset;
	int CttRebootTempSel_bit_offset;
};

/* For E1/E2/... chip discrimination */
struct tag_chipid {
	u32 size;
	u32 hw_code;
	u32 hw_subcode;
	u32 hw_ver;
	u32 sw_ver;
};

#endif /* __MTK_SOC_TEMP_LDRO_H__ */

