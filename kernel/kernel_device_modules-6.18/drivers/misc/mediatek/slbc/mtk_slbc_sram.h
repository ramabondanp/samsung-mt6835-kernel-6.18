/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __MTK_SLBC_SRAM_H__
#define __MTK_SLBC_SRAM_H__

/*
 * BIT Operation
 */
#define SLBC_BIT(_bit_) \
	((unsigned int)(1U << (_bit_)))
#define SLBC_BITMASK(_bits_) \
	(((unsigned int) -1 >> (31 - ((1) ? _bits_))) & \
	 ~((1U << ((0) ? _bits_)) - 1))
#define SLBC_BITS(_bits_, _val_) \
	(SLBC_BITMASK(_bits_) & \
	 ((_val_) << ((0) ? _bits_)))
#define SLBC_GET_BITS_VAL(_bits_, _reg_val_) \
	((_reg_val_) & (SLBC_BITMASK(_bits_)))
#define SLBC_GET_BITS_VAL_0(_bits_, _reg_val_) \
	(((_reg_val_) & (SLBC_BITMASK(_bits_))) >> ((0) ? _bits_))
#define SLBC_SET_BITS_VAL(_bits_, _reg_val_, _val_) \
	(((_reg_val_) & ~(SLBC_BITMASK(_bits_))) | \
	 ((_val_ << ((0) ? _bits_)) & (SLBC_BITMASK(_bits_))))

enum {
	SRAM_OFFSET_SCMI_WA = 0,
	SRAM_OFFSET_KTF_TEST,
};


#endif
