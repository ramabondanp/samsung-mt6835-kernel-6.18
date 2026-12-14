// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

/*! \file   connfem.c
 */

/*******************************************************************************
 * C O M P I L E R   F L A G S
 *******************************************************************************
 */

/*******************************************************************************
 * E X T E R N A L   R E F E R E N C E S
 *******************************************************************************
 */
#include "precomp.h"
#include "connfem.h"

/*******************************************************************************
 * C O N S T A N T S
 *******************************************************************************
 */
#define CONNFEM_DUMP_BUF 0
#define CFM_BUFSIZE 8192

#define CFM_MAX_FEM_NUM 6
#define CFM_MAX_PIN_NUM 5
#define CFM_MAX_LAYOUY_USG_NUM 8
#define CFM_MAX_STATE_NUM 32
#define CFM_MAX_STATE_CAT_NUM 8
#define CFM_MAX_ST_CAT_NUM 3
#define CFM_MAX_STATE_USG_NUM 10
#define CFM_MAX_ANTEL_NUM 27

/*******************************************************************************
 * D A T A   T Y P E S
 ******************************************************************************/
enum ENUM_INICMD_CONN_FEM_HEADER_T {
	ENUM_INICMD_CONN_FEM_HEADER_FEM  = 1,
	ENUM_INICMD_CONN_FEM_HEADER_SPDT = 2,
	ENUM_INICMD_CONN_FEM_HEADER_WF   = 3,
	ENUM_INICMD_CONN_FEM_HEADER_BT   = 4
};

enum ENUM_INICMD_CHANNEL_INFO_TYPE_T {
	ENUM_INICMD_CHANNEL_INFO_NO_ACTION = 0,
	ENUM_INICMD_CHANNEL_INFO_UNII_GROUP = 1,
	ENUM_INICMD_CHANNEL_INFO_RF_GROUP = 2,
	ENUM_INICMD_CHANNEL_INFO_CUSTOMIZED_GROUP = 3,
};

struct connfem_tlv_header {
	uint8_t  u1Tag;
	uint8_t  u1Version;
	uint16_t u2Len;
};

/* FEM Info */

struct fem_tt {
	uint8_t u1StateName;
	uint8_t u1TruthTable;
};

struct fem_info {
	uint32_t u4FemId;
	uint32_t u4Flag;
	uint8_t u1PinNum;
	uint8_t u1PinName[CFM_MAX_PIN_NUM];
	uint8_t u1StateNum;
	struct fem_tt rState[CFM_MAX_STATE_NUM];
};

struct fem_infos {
	uint8_t u1FemCount;
	uint8_t u1Reserve[3];
	struct fem_info rFem[CFM_MAX_FEM_NUM];
};

/* FEM Layout Usage */

struct layout_usage_pin {
	uint8_t u1PinName;
	uint8_t u1AntSelNo;
	uint8_t u1Polarity;
	uint8_t u1Reserve[1]; //4-byte alignment reserve
};

struct layout_usage {
	uint8_t u1BandPathWf;
	uint8_t u1BandPathBt;
	uint8_t u1FemIdx;
	uint8_t u1PinNum;
	struct layout_usage_pin rPin[CFM_MAX_PIN_NUM];
};

struct layout_usages {
	uint8_t u1LayoutUsageCount;
	uint8_t u1Reserve[3];
	uint32_t u4Flag;
	struct layout_usage rLayout[CFM_MAX_LAYOUY_USG_NUM];
};

/* FEM State Usage */

struct state_usage_cat {
	uint8_t u1Cat;   /* ENUM_INICMD_EFEM_STATE_CAT_T */
	uint8_t u1StateUsedNum;
	uint8_t u1StateUsedName[CFM_MAX_STATE_CAT_NUM];
};

struct state_usage {
	uint8_t u1Reserve0;
	uint8_t u1StateCatNum;
	uint8_t u1Reserve[2];
	struct state_usage_cat u1StateCat[CFM_MAX_ST_CAT_NUM];
};

struct channel_usage {
	uint8_t u1ChannelInfoType; /* ENUM_INICMD_CHANNEL_INFO_TYPE_T */
	uint8_t u1StageInfoMapping[CFM_MAX_STATE_USG_NUM];
};

struct fem_state_usage {
	uint8_t u1FemIdx;
	uint8_t u1StateUsgNum;
	struct channel_usage rChannelUsage;
	struct state_usage u1StateUsage[CFM_MAX_STATE_USG_NUM];
};

struct fem_state_usage_set {
	uint8_t u1FemCount;
	uint8_t u1Reserve[3];
	struct fem_state_usage rFem[CFM_MAX_FEM_NUM];
};

/* SPDT info */

struct antsel_pin {
	uint8_t u1AntSelNo;
	uint8_t u1FemPin;
	uint8_t u1Polarity;
};

struct spdt_info {
	uint8_t u1SpdtInfo;
	uint8_t u1SpdtInfo2;
	uint8_t u1SpdtInfo3;
	uint8_t u1SpdtInfo4;
	uint8_t u1SpdtInfo5;
	uint8_t u1PinNum;
	struct antsel_pin rPin[CFM_MAX_ANTEL_NUM];
};

typedef uint32_t (*cfm_parse)(const struct connfem_sku *pSku, uint32_t u4Idx);

/*******************************************************************************
 * PUBLIC DATA
 *******************************************************************************
 */

/*******************************************************************************
 * FUNCTION PROTOTYPE
 *******************************************************************************
 */
#if (CONNFEM_API_VERSION >= 3)
static void connfemDataToEmi(
	struct ADAPTER *prAdapter
);
static uint32_t connfemParseFemInfo(
	const struct connfem_sku *pSku, uint32_t u4Idx
);
static void connfemParseWifiCat(
	struct state_usage *pUsg,
	const struct connfem_sku_fem_truth_table_usage *prSkuUsg
);
static void connfemParseWifiUsage(
	struct fem_state_usage *pFem,
	const struct connfem_sku_fem_truth_table_usage_set *prSkuUsgSet
);
static uint32_t connfemParseWifi(
	const struct connfem_sku *pSku,
	uint32_t u4Idx
);
static uint32_t connfemParseSpdt(
	const struct connfem_sku *pSku,
	uint32_t u4Idx
);
static void connfemParseToBuf(
	const struct connfem_sku *pSku
);
#endif /* if (CONNFEM_API_VERSION >= 3) */
/*******************************************************************************
 * PRIVATE DATA
 *******************************************************************************
 */
#if (CONNFEM_API_VERSION >= 3)
static uint8_t g_au1Buf[CFM_BUFSIZE] = {0};
static uint32_t g_u4BufLen;
static cfm_parse g_aprCfmParse[] = {
	connfemParseFemInfo,
	connfemParseWifi,
	connfemParseSpdt
};
#endif /* if (CONNFEM_API_VERSION >= 3) */

/*******************************************************************************
 * PUBLIC FUNCTION
 *******************************************************************************
 */
void connfemDataDL(struct ADAPTER *prAdapter)
{
#if (CONNFEM_API_VERSION >= 3)
	const struct connfem_sku *pSku = NULL;

	/* get connfem sku data */
	connfem_sku_data(&pSku);

	if (pSku == NULL) {
		DBGLOG(INIT, ERROR, "%s, sku null\n", __func__);
		return;
	}

	connfemParseToBuf(pSku);
	connfemDataToEmi(prAdapter);
#else
	DBGLOG(INIT, ERROR, "%s, unsup ver:%d\n"
		, __func__
		, CONNFEM_API_VERSION);
#endif /* if (CONNFEM_API_VERSION >= 3) */
}

/*******************************************************************************
 * PRIVATE FUNCTION
 *******************************************************************************
 */
#if (CONNFEM_API_VERSION >= 3)
static void connfemDataToEmi(
	struct ADAPTER *prAdapter
)
{
	struct mt66xx_chip_info *prChipInfo = prAdapter->chip_info;
	struct GLUE_INFO *prGlueInfo = prAdapter->prGlueInfo;
	struct GL_HIF_INFO *prHifInfo = &prGlueInfo->rHifInfo;
	struct HIF_MEM_OPS *prMemOps = &prHifInfo->rMemOps;
	struct HIF_MEM *prMem = NULL;
	uint8_t *prEmi2Addr = NULL;

	if (prMemOps->getWifiMiscRsvEmi == NULL) {
		DBGLOG(INIT, ERROR, "%s getWifiMiscRsvEmi null\n", __func__);
		return;
	}

	prMem = prMemOps->getWifiMiscRsvEmi(prChipInfo,
		WIFI_MISC_MEM_BLOCK_CONNFEM);
	if (prMem == NULL) {
		DBGLOG(INIT, ERROR, "%s prMem null\n", __func__);
		return;
	}

	prEmi2Addr = (uint8_t *)prMem->va;
	if (prEmi2Addr == NULL) {
		DBGLOG(INIT, ERROR, "%s prEmi2Addr NULL\n", __func__);
		return;
	}

	if (g_u4BufLen > CFM_BUFSIZE) {
		DBGLOG(INIT, ERROR, "%s g_u4BufLen(%d) > buf sz(%d)\n"
			, __func__, g_u4BufLen, CFM_BUFSIZE);
		return;
	}

	kalMemCopyToIo(prEmi2Addr, g_au1Buf, g_u4BufLen);
}

static uint32_t connfemParseFemInfo(
	const struct connfem_sku *pSku,
	uint32_t u4Idx
)
{
	struct connfem_tlv_header *pHdr;
	struct fem_infos *pInfos;
	struct layout_usages *pLayoutUsg;
	struct layout_usage *pLo;
	const struct connfem_sku_layout *pSkuLo;
	uint8_t u1C1, u1C2;
	uint32_t u4StartIdx;

	/* TLV header */
	pHdr = (struct connfem_tlv_header *) &g_au1Buf[u4Idx];
	pHdr->u1Tag = ENUM_INICMD_CONN_FEM_HEADER_FEM;
	pHdr->u1Version = CONNFEM_API_VERSION;

	u4Idx += sizeof(struct connfem_tlv_header);
	u4StartIdx = u4Idx;

	/* Fem info: layout id */
	kalMemSet(&g_au1Buf[u4Idx], 0, sizeof(uint32_t));
	u4Idx += sizeof(uint32_t);

	/* Fem info: fem count */
	pInfos = (struct fem_infos *) &g_au1Buf[u4Idx];
	pInfos->u1FemCount = pSku->fem_count;
	u4Idx += sizeof(uint32_t);

	for (u1C1 = 0 ; u1C1 < pInfos->u1FemCount ; u1C1++) {
	/* Fem info: vid/pid */
		pInfos->rFem[u1C1].u4FemId =
			(pSku->fem[u1C1].info.vid << 16)
			| pSku->fem[u1C1].info.pid;
		pInfos->rFem[u1C1].u4Flag = pSku->fem[u1C1].info.flag;

	/* Fem info: pin */
		pInfos->rFem[u1C1].u1PinNum = pSku->fem[u1C1].ctrl_pin.count;
		for (u1C2 = 0; u1C2 < pInfos->rFem[u1C1].u1PinNum; u1C2++) {
			pInfos->rFem[u1C1].u1PinName[u1C2] =
			pSku->fem[u1C1].ctrl_pin.id[u1C2];
		}

		/* Fem info: state */
		pInfos->rFem[u1C1].u1StateNum =
			pSku->fem[u1C1].tt.logic_count;
		for (u1C2 = 0; u1C2 < pInfos->rFem[u1C1].u1StateNum;
			u1C2++) {
			pInfos->rFem[u1C1].rState[u1C2].u1StateName =
				pSku->fem[u1C1].tt.logic[u1C2].op;
			pInfos->rFem[u1C1].rState[u1C2].u1TruthTable =
				pSku->fem[u1C1].tt.logic[u1C2].binary;
		}
	}
	u4Idx += sizeof(struct fem_info) * pInfos->u1FemCount;

	/* Layout usage: layout count & flag */
	pLayoutUsg = (struct layout_usages *) &g_au1Buf[u4Idx];
	pLayoutUsg->u1LayoutUsageCount = pSku->layout_count;
	pLayoutUsg->u4Flag = pSku->layout_flag;
	u4Idx += sizeof(uint32_t) * 2;

	for (u1C1 = 0; u1C1 < pLayoutUsg->u1LayoutUsageCount; u1C1++) {
		pLo = &pLayoutUsg->rLayout[u1C1];
		pSkuLo = &pSku->layout[u1C1];

		pLo->u1BandPathWf = pSkuLo->bandpath[1];
		pLo->u1BandPathBt = pSkuLo->bandpath[2];
		pLo->u1FemIdx = pSkuLo->fem_idx;
		pLo->u1PinNum = pSkuLo->pin_count;

		for (u1C2 = 0; u1C2 < pLo->u1PinNum; u1C2++) {
			pLo->rPin[u1C2].u1PinName = pSkuLo->pinmap[u1C2].pin2;
			pLo->rPin[u1C2].u1AntSelNo = pSkuLo->pinmap[u1C2].pin1;
			pLo->rPin[u1C2].u1Polarity = pSkuLo->pinmap[u1C2].flag;
		}
	}
	u4Idx += (sizeof(struct layout_usage) * pLayoutUsg->u1LayoutUsageCount);

	pHdr->u2Len = u4Idx - u4StartIdx;
	return u4Idx;
}

static void connfemParseWifiCat(
	struct state_usage *pUsg,
	const struct connfem_sku_fem_truth_table_usage *prSkuUsg
)
{
	uint8_t u1C, u1C2;
	struct state_usage_cat *pCat;
	const struct connfem_sku_fem_logic_cat *prSkuCat;

	pUsg->u1StateCatNum = prSkuUsg->cat_count;

	for (u1C = 0; u1C < pUsg->u1StateCatNum; u1C++) {
		prSkuCat = &prSkuUsg->cat[u1C];
		pCat = &pUsg->u1StateCat[u1C];

		pCat->u1Cat = prSkuCat->id;
		pCat->u1StateUsedNum = prSkuCat->op_count;

		for (u1C2 = 0; u1C2 < pCat->u1StateUsedNum; u1C2++)
			pCat->u1StateUsedName[u1C2]	=
				(uint8_t)prSkuCat->op[u1C2];
	}
}

static void connfemParseWifiUsage(
	struct fem_state_usage *pFem,
	const struct connfem_sku_fem_truth_table_usage_set *prSkuUsgSet
)
{
	uint8_t u1U, u1C;
	uint32_t u4Unii;
	struct channel_usage *pChUsg = &pFem->rChannelUsage;
	const struct connfem_sku_fem_truth_table_usage *prSkuUsg;

	pFem->u1StateUsgNum = prSkuUsgSet->usg_count;

	for (u1U = 0; u1U < pFem->u1StateUsgNum; u1U++) {
		prSkuUsg = &prSkuUsgSet->usg[u1U];
		u4Unii = prSkuUsg->unii;

		/* UNII Mapping */
		if (u4Unii == 0) {
			pChUsg->u1ChannelInfoType =
				ENUM_INICMD_CHANNEL_INFO_NO_ACTION;
		} else {
			pChUsg->u1ChannelInfoType =
				ENUM_INICMD_CHANNEL_INFO_UNII_GROUP;
			for (u1C = 0; u1C < CFM_MAX_STATE_USG_NUM; u1C++) {
				if ((1 << u1C) &
					u4Unii)
					pChUsg->u1StageInfoMapping[u1C] = u1U;
			}
		}

		connfemParseWifiCat(&pFem->u1StateUsage[u1U], prSkuUsg);
	}
}

static uint32_t connfemParseWifi(const struct connfem_sku *pSku, uint32_t u4Idx)
{
	struct connfem_tlv_header *pHdr;
	struct fem_state_usage_set *pFemUsgSet;
	uint8_t u1Cnt;
	uint32_t u4StartIdx;

	/* TLV header */
	pHdr = (struct connfem_tlv_header *) &g_au1Buf[u4Idx];
	pHdr->u1Tag = ENUM_INICMD_CONN_FEM_HEADER_WF;
	pHdr->u1Version = CONNFEM_API_VERSION;

	u4Idx += sizeof(struct connfem_tlv_header);
	u4StartIdx = u4Idx;

	/* ConnFemWf: fem count */
	pFemUsgSet = (struct fem_state_usage_set *) &g_au1Buf[u4Idx];
	pFemUsgSet->u1FemCount = pSku->fem_count;
	u4Idx += sizeof(uint32_t);

	for (u1Cnt = 0; u1Cnt < pFemUsgSet->u1FemCount; u1Cnt++) {
		pFemUsgSet->rFem[u1Cnt].u1FemIdx = u1Cnt;
		connfemParseWifiUsage(&pFemUsgSet->rFem[u1Cnt],
			&pSku->fem[u1Cnt].tt_usg_set[CONNFEM_RADIO_WF]);
	}

	u4Idx += sizeof(struct fem_state_usage) * pFemUsgSet->u1FemCount;
	pHdr->u2Len = u4Idx - u4StartIdx;

	return u4Idx;
}

static uint32_t connfemParseSpdt(const struct connfem_sku *pSku, uint32_t u4Idx)
{
	struct connfem_tlv_header *pHdr;
	struct spdt_info *pSpdt;
	uint8_t u1Val = 0, u1Cnt;
	uint32_t u4StartIdx;

	/* TLV header */
	pHdr = (struct connfem_tlv_header *) &g_au1Buf[u4Idx];
	pHdr->u1Tag = ENUM_INICMD_CONN_FEM_HEADER_SPDT;
	pHdr->u1Version = CONNFEM_API_VERSION;

	u4Idx += sizeof(struct connfem_tlv_header);
	u4StartIdx = u4Idx;

	/* SPDT info */
	pSpdt = (struct spdt_info *) &g_au1Buf[u4Idx];

	connfem_sku_flag_u8(CONNFEM_SUBSYS_NONE, "fe-ant-cnt", &u1Val);
	pSpdt->u1SpdtInfo = u1Val;

	connfem_sku_flag_u8(CONNFEM_SUBSYS_NONE, "fe-conn-dpdt-sp3t", &u1Val);
	pSpdt->u1SpdtInfo2 = u1Val;

	connfem_sku_flag_u8(CONNFEM_SUBSYS_NONE, "fe-conn-spdt", &u1Val);
	pSpdt->u1SpdtInfo3 = u1Val;

	connfem_sku_flag_u8(CONNFEM_SUBSYS_NONE, "fe-bt-wf-usage", &u1Val);
	pSpdt->u1SpdtInfo4 = u1Val;

	connfem_sku_flag_u8(CONNFEM_SUBSYS_NONE, "fe-conn-spdt-2", &u1Val);
	pSpdt->u1SpdtInfo5 = u1Val;

	pSpdt->u1PinNum = pSku->spdt.pin_count;
	for (u1Cnt = 0 ; u1Cnt < pSku->spdt.pin_count; u1Cnt++) {
		pSpdt->rPin[u1Cnt].u1AntSelNo = pSku->spdt.pinmap[u1Cnt].pin1;
		pSpdt->rPin[u1Cnt].u1FemPin = pSku->spdt.pinmap[u1Cnt].pin2;
		pSpdt->rPin[u1Cnt].u1Polarity = pSku->spdt.pinmap[u1Cnt].flag;
	}
	u4Idx += sizeof(struct spdt_info);

	pHdr->u2Len = u4Idx - u4StartIdx;
	return u4Idx;
}

static void connfemParseToBuf(const struct connfem_sku *pSku)
{
	uint32_t u4Cnt, u4Idx = 0;

	for (u4Cnt = 0; u4Cnt < ARRAY_SIZE(g_aprCfmParse); u4Cnt++) {
		u4Idx = g_aprCfmParse[u4Cnt](pSku, u4Idx);
		DBGLOG(INIT, ERROR, "%s, c:%d len:%d\n"
			, __func__, u4Cnt, u4Idx);
	}

	g_u4BufLen = u4Idx;

#if (CONNFEM_DUMP_BUF == 1)
	/* Hex Dump g_au1Buf */
	uint32_t u4Line = 0, u4Buf = 0, u4Byte;

	/* Hex Dump g_au1Buf in xxd format */
	for (u4Line = 0; u4Line < g_u4BufLen; u4Line += 16) {
		DBGLOG(INIT, ERROR, "%08x: ", u4Line);

		/* Hex values */
		for (u4Buf = 0; u4Buf < 16; u4Buf++) {
			u4Byte = u4Line + u4Buf;
			if (u4Byte < g_u4BufLen)
				DBGLOG(INIT, ERROR, "%02x ", g_au1Buf[u4Byte]);
			else
				DBGLOG(INIT, ERROR, "   ");
		}

		DBGLOG(INIT, ERROR, "\n");
	}
#endif
}
#endif /* #if (CONNFEM_API_VERSION >= 3) */
