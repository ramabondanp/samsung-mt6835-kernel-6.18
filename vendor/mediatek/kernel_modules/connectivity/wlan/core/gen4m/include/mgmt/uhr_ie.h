/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef _UHR_IE_H
#define _UHR_IE_H

#if (CFG_SUPPORT_802_11BN == 1)

#define UHR_MAC_CAP_BYTE_NUM                            (5) /* TBD */
#define UHR_PHY_CAP_BYTE_NUM                            (4) /* TBD */

/*
 *  802.11bn: 9.4.2.x UHR cap IE
 */
__KAL_ATTRIB_PACKED_FRONT__
struct IE_UHR_CAP {
	u_int8_t  ucId;
	u_int8_t  ucLength;
	u_int8_t  ucExtId;
	u_int8_t  ucUhrMacCap[UHR_MAC_CAP_BYTE_NUM]; /* BIT0 ~ BITX */
	u_int8_t  ucUhrPhyCap[UHR_PHY_CAP_BYTE_NUM]; /* BIT0 ~ BITX */
	u_int8_t  aucVarInfo[];
} __KAL_ATTRIB_PACKED__;

/*
 * Indicates support for the DPS.
 */
#define UHR_MAC_CAP_DPS_SUPPORT BIT(0)

#define SET_UHR_MAC_CAP_DPS_SUPPORT(_aucMacCapInfo) \
		(_aucMacCapInfo[0] |= UHR_MAC_CAP_DPS_SUPPORT)

#define GET_UHR_MAC_CAP_DPS_SUPPORT(_aucMacCapInfo) \
		(_aucMacCapInfo[0] & UHR_MAC_CAP_DPS_SUPPORT)

/*
 * Indicates support for the DPS Assisting.
 */
#define UHR_MAC_CAP_DPS_ASSIST BIT(1)

#define SET_UHR_MAC_CAP_DPS_ASSIST(_aucMacCapInfo) \
		(_aucMacCapInfo[0] |= UHR_MAC_CAP_DPS_ASSIST)

#define GET_UHR_MAC_CAP_DPS_ASSIST(_aucMacCapInfo) \
		(_aucMacCapInfo[0] & UHR_MAC_CAP_DPS_ASSIST)

/*
 * Indicates support for multi-link power management.
 */
#define UHR_MAC_CAP_ML_PWR_MANAGEMENT BIT(2)

#define SET_UHR_MAC_CAP_ML_PWR_MANAGEMENT(_aucMacCapInfo) \
		(_aucMacCapInfo[0] |= UHR_MAC_CAP_ML_PWR_MANAGEMENT)

#define GET_UHR_MAC_CAP_ML_PWR_MANAGEMENT(_aucMacCapInfo) \
		(_aucMacCapInfo[0] & UHR_MAC_CAP_ML_PWR_MANAGEMENT)

/*
 * Indicates support for NPCA.
 */
#define UHR_MAC_CAP_NPCA BIT(4)

#define SET_UHR_MAC_CAP_NPCA(_aucMacCapInfo) \
		(_aucMacCapInfo[0] |= UHR_MAC_CAP_NPCA)

#define GET_UHR_MAC_CAP_NPCA(_aucMacCapInfo) \
		(_aucMacCapInfo[0] & UHR_MAC_CAP_NPCA)

/*
 * Indicates support for BSR Enhancement.
 */
#define UHR_MAC_CAP_BSR_ENHANCE BIT(5)

#define SET_UHR_MAC_CAP_BSR_ENHANCE(_aucMacCapInfo) \
		(_aucMacCapInfo[0] |= UHR_MAC_CAP_BSR_ENHANCE)

#define GET_UHR_MAC_CAP_BSR_ENHANCE(_aucMacCapInfo) \
		(_aucMacCapInfo[0] & UHR_MAC_CAP_BSR_ENHANCE)

/*
 * Indicates support for additional mapped TID.
 */
#define UHR_MAC_CAP_AD_MAPPED_TID BIT(6)

#define SET_UHR_MAC_CAP_AD_MAPPED_TID(_aucMacCapInfo) \
		(_aucMacCapInfo[0] |= UHR_MAC_CAP_AD_MAPPED_TID)

#define GET_UHR_MAC_CAP_AD_MAPPED_TID(_aucMacCapInfo) \
		(_aucMacCapInfo[0] & UHR_MAC_CAP_AD_MAPPED_TID)


#define UHR_RESET_MAC_CAP(_aucMacCapInfo) \
	(memset(_aucMacCapInfo, 0, UHR_MAC_CAP_BYTE_NUM))

#define UHR_RESET_PHY_CAP(_aucPhyCapInfo) \
	(memset(_aucPhyCapInfo, 0, UHR_PHY_CAP_BYTE_NUM))


/*
 *  802.11bn: 9.4.2.x UHR OP IE
 */
__KAL_ATTRIB_PACKED_FRONT__
struct IE_UHR_OP {
	u_int8_t  ucId;
	u_int8_t  ucLength;
	u_int8_t  ucExtId;
	u_int16_t u2UhrOpParams;
	u_int32_t u4UhrBasicMcsNssSet;
	u_int8_t  aucVarInfo[]; /* ucUhrOpInfo */
} __KAL_ATTRIB_PACKED__;

#define UHR_OP_PARAM_DPS_ENABLED BIT(0)
#define UHR_OP_PARAM_NPCA_ENABLED BIT(1)
#define UHR_OP_PARAM_DBE_ENABLED BIT(2)
#define UHR_OP_PARAM_PEDCA_ENABLED BIT(3)
/* BIT(4...15) reserved */

#define UHR_RESET_OP(_aucOpInfo) \
	(_aucOpInfo = 0)

#endif /* CFG_SUPPORT_802_11BN */
#endif /* !_UHR_IE_H */
