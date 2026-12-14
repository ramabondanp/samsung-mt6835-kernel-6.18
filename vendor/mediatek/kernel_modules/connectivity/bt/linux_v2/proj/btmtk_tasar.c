/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2024 MediaTek Inc.
 */


/******************************************************************************
 *                         C O M P I L E R   F L A G S
 ******************************************************************************
 */

/******************************************************************************
 *                    E X T E R N A L   R E F E R E N C E S
 ******************************************************************************
 */

#include "btmtk_tasar.h"
#include "btmtk_main.h"

/******************************************************************************
 *                              C O N S T A N T S
 ******************************************************************************
 */

/******************************************************************************
 *                             D A T A   T Y P E S
 ******************************************************************************
 */


/******************************************************************************
 *                            P U B L I C   D A T A
 ******************************************************************************
 */
extern struct btmtk_dev *g_sbdev;

/******************************************************************************
 *                           P R I V A T E   D A T A
 ******************************************************************************s
 */

static struct btmtk_tasar g_tasar;
static struct tasar_scenrio_ctrl mdTasarScenrio;
static spinlock_t md_tasar_lock;

static struct tasar_country g_rTasarCountryTbl_reg0[] = {
	{{'T', 'W'}}, {{'J', 'P'}}
};
static struct tasar_country g_rTasarCountryTbl_reg1[] = {
	{{'A', 'D'}}
};
static struct tasar_country g_rTasarCountryTbl_reg2[] = {
	{{'A', 'E'}}
};
static struct tasar_country g_rTasarCountryTbl_reg3[] = {
	{{'A', 'G'}}
};
static struct tasar_country g_rTasarCountryTbl_reg4[] = {
	{{'A', 'I'}}
};
static struct tasar_country g_rTasarCountryTbl_reg5[] = {
	{{'A', 'L'}}
};
static struct tasar_country g_rTasarCountryTbl_reg6[] = {
	{{'A', 'M'}}
};
static struct tasar_country g_rTasarCountryTbl_reg7[] = {
	{{'A', 'T'}}
};
static struct tasar_country g_rTasarCountryTbl_reg8[] = {
	{{'B', 'B'}}
};
static struct tasar_country g_rTasarCountryTbl_reg9[] = {
	{{'B', 'E'}}
};
static struct tasar_country g_rTasarCountryTbl_reg10[] = {
	{{'B', 'E'}}
};
static struct tasar_country g_rTasarCountryTbl_reg11[] = {
	{{'B', 'E'}}
};

static struct tasar_country_tbl_all g_rTasarCountryTbl[] =
{
	REG_TBL_REG(g_rTasarCountryTbl_reg0, "REG0_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg1, "REG1_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg2, "REG2_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg3, "REG3_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg4, "REG4_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg5, "REG5_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg6, "REG6_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg7, "REG7_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg8, "REG8_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg9, "REG9_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg10, "REG10_ConnsysTasar.cfg"),
	REG_TBL_REG(g_rTasarCountryTbl_reg11, "REG11_ConnsysTasar.cfg")
};

/******************************************************************************
 *                                 M A C R O S
 ******************************************************************************
 */
#define TASAR_LOG 0
#define TASAR_COUNTRY_TBL_SIZE (sizeof(g_rTasarCountryTbl)/sizeof(struct tasar_country_tbl_all))

/******************************************************************************
 *                  F U N C T I O N   D E C L A R A T I O N S
 ******************************************************************************
 */

/******************************************************************************
 * 	                          F U N C T I O N S
 ******************************************************************************
 */

static void btmtk_array_reverse_copy(uint8_t* dest, uint8_t* src, uint32_t cnt) {
	int i = 0;

	for (i = 0; i < cnt; i++) {
		dest[i] = src[cnt - 1 - i];
	}
}

uint32_t btmtk_tasar_data_extract(uint8_t* ctx, uint32_t cnt);
uint32_t btmtk_tasar_data_extract(uint8_t* ctx, uint32_t cnt) {
	uint32_t i, j = 0;

	for (i = 0; i < cnt; i++)
		j += ctx[i] << (i * 8);
	return j;
}

static void btmtk_tasar_dump_config(struct tasar_config *rCfg)
{
	if (!rCfg) {
		BTMTK_WARN("%s: rCfg is NULL", __func__);
		return;
	}

	BTMTK_DBG("[TAS]tasar_config adr = %p, size:%lu",
		rCfg, sizeof(struct tasar_config));
	BTMTK_DBG("[TAS]version adr = %p, size:%lu",
		&rCfg->version[0], sizeof(rCfg->version));
	BTMTK_DBG("[TAS]common adr = %p, size:%lu",
		&rCfg->common, sizeof(rCfg->common));
	BTMTK_DBG("[TAS]reg_specific adr = %p, size:%lu",
		&rCfg->reg_specific, sizeof(rCfg->reg_specific));
	BTMTK_DBG("[TAS]chngrp[0] adr = %p, size:%lu",
		&rCfg->chngrp[0], sizeof(rCfg->chngrp[0]));
	BTMTK_DBG("[TAS]plimit[0] adr = %p, size:%lu",
		&rCfg->plimit[0], sizeof(rCfg->plimit[0]));

	BTMTK_DBG("[TAS]version [%d]", TAS_VERSION(rCfg));
}

static bool btmtk_tasar_update_config(struct btmtk_tasar *pTasar, int8_t *pcFileName)
{
	const u8 *pucConfigBuf = NULL;
	uint32_t u4ConfigReadLen = 0;
#if (TASAR_LOG == 1)
	uint32_t i = 0, j = 0;
#endif
	const struct firmware *fw_entry = NULL;
	struct device *dev = NULL;
	int err = 0;

	BTMTK_DBG("%s: begin setting_file_name = %s", __func__, pcFileName);
	err = request_firmware(&fw_entry, pcFileName, dev);
	if (err != 0 || fw_entry == NULL) {
		BTMTK_WARN("%s: request_firmware fail, maybe file %s not exist, err = %d, fw_entry = %p",
				__func__, pcFileName, err, fw_entry);
		if (fw_entry)
			release_firmware(fw_entry);
		return FALSE;
	}

	BTMTK_DBG("%s: setting file request_firmware size %zu success", __func__, fw_entry->size);

	pucConfigBuf = fw_entry->data;
	u4ConfigReadLen = fw_entry->size;

	if (!pucConfigBuf) {
		BTMTK_INFO("[TAS] File invalid");
		return FALSE;
	}

	BTMTK_INFO("%s: [TAS] structure size/file size[%lu/%d]", __func__, sizeof(pTasar->rTasarCfg), u4ConfigReadLen);

	if (sizeof (pTasar->rTasarCfg) != u4ConfigReadLen) {
		BTMTK_INFO("%s: [TAS] invalid file size", __func__);
		return FALSE;
	}

 #if (TASAR_LOG == 1)
	for (i = 0; i < u4ConfigReadLen - 16; i = i + 16) {
		BTMTK_INFO("%s: [TAS] pucConfigBuf[%x~%x] : %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x",
			__func__,
			i, i + 15,
			pucConfigBuf[0 + i],pucConfigBuf[1 + i],pucConfigBuf[2 + i],pucConfigBuf[3 + i],
			pucConfigBuf[4 + i],pucConfigBuf[5 + i],pucConfigBuf[6 + i],pucConfigBuf[7 + i],
			pucConfigBuf[8 + i],pucConfigBuf[9 + i],pucConfigBuf[10 + i],pucConfigBuf[11 + i],
			pucConfigBuf[12 + i],pucConfigBuf[13 + i],pucConfigBuf[14 + i],pucConfigBuf[15 + i]);
	}
	for (j = i; j < u4ConfigReadLen; j++){
		BTMTK_INFO("%s: [TAS] pucConfigBuf[%x] %x", __func__, j, pucConfigBuf[j]);
	}
#endif // (TASAR_LOG == 1)

	memcpy(&pTasar->rTasarCfg, pucConfigBuf, u4ConfigReadLen);
	release_firmware(fw_entry);

	btmtk_tasar_dump_config(&pTasar->rTasarCfg);

    return TRUE;
}

static uint32_t btmtk_tasar_search_reg(struct tasar_scenrio_ctrl rScenrio)
{
	uint32_t i, j;
	uint16_t u2CountryCode = 0;

	for(i = 0; i < TASAR_COUNTRY_TBL_SIZE; i++){
		for(j = 0; j < g_rTasarCountryTbl[i].cnt; j++){

			u2CountryCode =
				(((uint16_t) g_rTasarCountryTbl[i].tbl[j].aucCountryCode[0] << 8) |
				(uint16_t) g_rTasarCountryTbl[i].tbl[j].aucCountryCode[1]);
			BTMTK_INFO("%s: [TAS] Tbl:[group=%d][idx=%d]/CC:[%c%c=0x%x]/FileName:[%s]",
				__func__, i, j,
				g_rTasarCountryTbl[i].tbl[j].aucCountryCode[0],
				g_rTasarCountryTbl[i].tbl[j].aucCountryCode[1],
				u2CountryCode,
				g_rTasarCountryTbl[i].ucFileName);

			if (rScenrio.u2CountryCode == u2CountryCode) {
				return i;
			}
		}
	}

	/* return TASAR_COUNTRY_TBL_SIZE mean no match found*/
	BTMTK_INFO("%s: [TAS] no match reg found in this cc 0x%x",
		__func__, rScenrio.u2CountryCode);

	return TASAR_COUNTRY_TBL_SIZE;
}

void btmtk_tasar_var_init(void)
{
	/* Reset to default status when BT on */
	g_tasar.rTasarScenrio.u4RegTblIndex = TASAR_COUNTRY_TBL_SIZE;
	g_tasar.rTasarScenrio.u2CountryCode = 0;
	g_tasar.rTasarScenrio.u4Eci = 0xFFFF;
	g_tasar.rTasarScenrio.eMethod = TASAR_CONTROL_METHOD_REG;

	BTMTK_INFO("%s: reg:%d, CC:0x%x, Eci:%d",
		__func__,
		g_tasar.rTasarScenrio.u4RegTblIndex,
		g_tasar.rTasarScenrio.u2CountryCode,
		g_tasar.rTasarScenrio.u4Eci);
}

void btmtk_tasar_md_var_init(void)
{
	unsigned long flags;

	spin_lock_init(&md_tasar_lock);

	/* Reset to default status when BT init */
	spin_lock_irqsave(&md_tasar_lock, flags);
	mdTasarScenrio.u4RegTblIndex = TASAR_COUNTRY_TBL_SIZE;
	mdTasarScenrio.u2CountryCode = 0;
	mdTasarScenrio.u4Eci = 0xFFFF;
	mdTasarScenrio.eMethod = TASAR_CONTROL_METHOD_REG;
	spin_unlock_irqrestore(&md_tasar_lock, flags);

	BTMTK_INFO("%s: reg:%d, CC:0x%x, Eci:%d",
		__func__,
		mdTasarScenrio.u4RegTblIndex,
		mdTasarScenrio.u2CountryCode,
		mdTasarScenrio.u4Eci);
}

/* one shot para cmd */
static int btmtk_tasar_init_para_cmd(struct btmtk_dev *bdev, struct btmtk_tasar *pTasar) {

	u8 cmd[] = { 0x01, 0x2D, 0xFC, 0x30,
				 0x0D,					// sub opcode
				 0x00, 0x00, 0x00, 0x00,		// conn_status_resend_interval
				 0x00, 0x00, 0x00, 0x00,		// conn_status_resend_times
				 0x00, 0x00,				// scf_uart_err_margin
				 0x00,					// time_window_0_sec
				 0x00,					// time_window_2_sec
				 0x00,					// time_window_4_sec
				 0x00,					// time_window_30_sec
				 0x00,					// time_window_60_sec
				 0x00,					// time_window_100_sec
				 0x00,					// time_window_360_sec
				 0x00, 0x00,				// scf_chips_lat_margin
				 0x00, 0x00,				// scf_de_limit_margin
				 0x00, 0x00,				// scf_md_de_limit
				 0x00, 0x00,				// scf_conn_de_limit
				 0x00, 0x00, 0x00, 0x00,		// md_max_ref_period
				 0x00, 0x00,				// md_max_power
				 0x00,					// joint_mode
				 0x00, 0x00,				// scf_conn_off_margin
				 0x00, 0x00,				// scf_md_off_margin
				 0x00,					// scf_chg_instant_en
				 0x00,					// is_fbo_en
				 0x00,					// bt_ta_ver
				 0x00,					// wifi_ta_ver
				 0x00, 0x00,				// scf_sub6_expire_thresh
				 0x00,					// smooth_chg_speed_scale
				 0x00,					// regulatory
				 0x00,					// max_scf_wf_flight
				 0x00,					// max_scf_bt_flight
				 0x00};					// max_scf_conn_flight

	u8 evt[] = {0x04, 0x0E, 0x04, 0x01, 0x2D, 0xFC};
	u8 *para_ptr = &cmd[5];
	int ret = 0;

	BTMTK_DBG("%s", __func__);

	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

	if (!btmtk_wait_dynamic_fwdl_done(bdev)) {
		BTMTK_WARN("%s: btmtk_wait_dynamic_fwdl_done fail, skip", __func__);
		return 0;
	}

	/* update para common part */
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.common.ucConnStatusResendInterval, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.common.ucConnStatusResendtimes, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.common.ucScfUartErrMargin, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.common.ucTimeWindow0Sec, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.common.ucTimeWindow2Sec, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.common.ucTimeWindow4Sec, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.common.ucTimeWindow30Sec, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.common.ucTimeWindow60Sec, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.common.ucTimeWindow100Sec, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.common.ucTimeWindow360Sec, FALSE);

	/* update para reg specific part */
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucScfChipsLatMargin, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucScfDeLimitMargin, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucScfMdDeLimit, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucScConnDeLimit, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucMdMaxRefPeriod, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucMdMaxPower, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucJointMode, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucScfConnOffMargin, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucScfMdOffMargin, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucScfChgInstantEn, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucIsFboEn, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucBtTaVer, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucWifiTaVer, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, pTasar->rTasarCfg.reg_specific.ucScfSub6ExpireThresh, TRUE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucSmoothChgSpeedScale, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucRegulatory, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucMaxScfWfFlight, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucMaxScfBTFlight, FALSE);
	LITTLE_TO_BIG_ENDIAN_COPY(para_ptr, &pTasar->rTasarCfg.reg_specific.ucMaxScfConnFlight, FALSE);

	BTMTK_INFO_RAW(bdev, cmd, sizeof(cmd), "%s: len[%lu]", __func__, sizeof(cmd));

	ret = btmtk_main_send_cmd(bdev,
			cmd, sizeof(cmd), evt, sizeof(evt),
			DELAY_TIMES, RETRY_TIMES, BTMTK_TX_CMD_FROM_DRV, CMD_NO_NEED_FILTER);

	/* event status */
	if (bdev->io_buf[6] != 0x00) {
		BTMTK_WARN("%s Rejected by fw. Do not send cmd after tasar enable", __func__);
		return 0;
	}

	if (ret < 0) {
		BTMTK_WARN("%s fail, ret[%d]", __func__, ret);
		return -1;
	}

	return ret;
}

/* Dynamci para cmd */
static int btmtk_tasar_update_eci(struct btmtk_dev *bdev, struct btmtk_tasar *pTasar, unsigned int newEci) {

	u8 cmd[] = { 0x01, 0x2D, 0xFC, 0x15,
				 0x08,				// sub opcode
				 0xFF,				// Plimit (min value of every ant of band, for script mode test)
				 0x00, 0x00,			// BT scaling factor (format u1.15)
				 0x00, 0x00,			// WIFI scaling factor (format u1.15)
				 0x00, 0x00,			// sub 6 scaling factor (format u1.15)
				 0x00, 0x00,			// mmw 6 scaling factor (format u1.15)
				 0x7F,				// Fixed power (normal case use 0x7F)
				 0x01,				// Scenario (0: test caset, 1: normal case)
				 0x00,				// Plimit ANT0 2G
				 0x00,				// Plimit ANT0 5G
				 0x00,				// Plimit ANT0 6G
				 0x00,				// Plimit ANT1 2G
				 0x00,				// Plimit ANT1 5G
				 0x00,				// Plimit ANT1 6G
				 0x00,				// Plimit ANT2 2G
				 0x00,				// Plimit ANT2 5G
				 0x00};				// Plimit ANT2 6G
	u8 evt[] = {0x04, 0x0E, 0x04, 0x01, 0x2D, 0xFC};
	int ret = 0, i = 0, pos = 0;

	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

	if (!btmtk_wait_dynamic_fwdl_done(bdev)) {
		BTMTK_WARN("%s: btmtk_wait_dynamic_fwdl_done fail, skip", __func__);
		return 0;
	}

	if (pTasar->rTasarScenrio.u4Eci == newEci) {
		BTMTK_INFO("%s: same ECI[%u], not update", __func__, newEci);
		return 0;
	}

	if (newEci >= TASAR_ECI_NUM) {
		BTMTK_WARN("%s: ECI[%u] invalid", __func__, newEci);
		return -1;
	}

	BTMTK_DBG("%s: ucBTCust[%u], ucWifiCust[%u], ucSub6Cust[%u], ucMmw6Cust[%u]",
				__func__,
				pTasar->rTasarCfg.plimit[newEci].scf_factor.ucBTCust,
				pTasar->rTasarCfg.plimit[newEci].scf_factor.ucWifiCust,
				pTasar->rTasarCfg.plimit[newEci].scf_factor.ucSub6Cust,
				pTasar->rTasarCfg.plimit[newEci].scf_factor.ucMmw6Cust);

	/* scaling factor for radios */
	pos = 6;
	TRANSFER_U115(pTasar->rTasarCfg.plimit[newEci].scf_factor.ucBTCust, &cmd[pos]);
	pos += 2;
	TRANSFER_U115(pTasar->rTasarCfg.plimit[newEci].scf_factor.ucWifiCust, &cmd[pos]);
	pos += 2;
	TRANSFER_U115(pTasar->rTasarCfg.plimit[newEci].scf_factor.ucSub6Cust, &cmd[pos]);
	pos += 2;
	TRANSFER_U115(pTasar->rTasarCfg.plimit[newEci].scf_factor.ucMmw6Cust, &cmd[pos]);

	/* BT p_limit (2G, 5G, 6G)*/
	pos = 16;
	for (i = 0; i < TASAR_BT_CHANNEL_GRP_NUM; i++) {
		cmd[pos + i] = pTasar->rTasarCfg.plimit[newEci].bt_plimit[i].ucAnt0;
		cmd[pos + i + 3] = pTasar->rTasarCfg.plimit[newEci].bt_plimit[i].ucAnt1;
		cmd[pos + i + 6] = pTasar->rTasarCfg.plimit[newEci].bt_plimit[i].ucAnt2;
	}

	/* get the min plimit value */
	for (i = 0; i < TASAR_BT_CHANNEL_GRP_NUM * 3; i++) {
		cmd[5] = MIN(cmd[5], cmd[pos + i]);
	}

	BTMTK_INFO_RAW(bdev, cmd, sizeof(cmd), "%s: TAS-version[0x%x] reg[%d] newEci[%u] len[%lu]",
				__func__, TAS_VERSION((&pTasar->rTasarCfg)), pTasar->rTasarScenrio.u4RegTblIndex,
				newEci, sizeof(cmd));

	ret = btmtk_main_send_cmd(bdev,
			cmd, sizeof(cmd), evt, sizeof(evt),
			DELAY_TIMES, RETRY_TIMES, BTMTK_TX_CMD_FROM_DRV, CMD_NO_NEED_FILTER);

	/* event status */
	if (bdev->io_buf[6] != 0x00) {
		BTMTK_WARN("%s Rejected by fw. Do not send cmd after tasar enable", __func__);
		return 0;
	}

	if (ret < 0) {
		BTMTK_WARN("%s fail, ret[%d]", __func__, ret);
		return -1;
	}

	/* update record */
	pTasar->rTasarScenrio.u4Eci = newEci;

	return 0;
}

/* one shot enable cmd */
static int btmtk_tasar_enable_cmd(struct btmtk_dev *bdev, struct btmtk_tasar *pTasar) {


	u8 cmd[] = { 0x01, 0x2D, 0xFC, 0x09,
				 0x0A,			// [4] sub opcode
				 0x03,			// [5] bt_ta_ver, 0x00-0x03
				 0x00, 0x00,		// [6-7] invalid field, not use
				 0xFF, 0xFF,		// [8-9] fixed time window, normal case use 0xFFFF
				 0x00,			// [10] REG
				 0x00, 0x00};		// [11-12] Min WF SD for 2.X, normal case use 0x0000
	u8 evt[] = {0x04, 0x0E, 0x04, 0x01, 0x2D, 0xFC};
	int ret = 0;


	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

	if (!btmtk_wait_dynamic_fwdl_done(bdev)) {
		BTMTK_WARN("%s: btmtk_wait_dynamic_fwdl_done fail, skip", __func__);
		return 0;
	}

	/* update para */
	cmd[5] = pTasar->rTasarCfg.reg_specific.ucBtTaVer;
	cmd[10] = pTasar->rTasarCfg.reg_specific.ucRegulatory;

	BTMTK_INFO_RAW(bdev, cmd, sizeof(cmd), "%s: countryCode[%c%c=0x%x] len[%lu]",
				__func__,
				(pTasar->rTasarScenrio.u2CountryCode >> 8) & 0xFF,
				pTasar->rTasarScenrio.u2CountryCode & 0xFF,
				pTasar->rTasarScenrio.u2CountryCode,
				sizeof(cmd));

	ret = btmtk_main_send_cmd(bdev,
			cmd, sizeof(cmd), evt, sizeof(evt),
			DELAY_TIMES, RETRY_TIMES, BTMTK_TX_CMD_FROM_DRV, CMD_NO_NEED_FILTER);

	/* event status */
	if (bdev->io_buf[6] != 0x00) {
		BTMTK_WARN("%s Rejected by fw. Do not send cmd after tasar enable", __func__);
		return 0;
	}

	if (ret < 0) {
		BTMTK_WARN("%s fail, ret[%d]", __func__, ret);
		return -1;
	}

	return ret;
}

void btmtk_tasar_update_reg(struct btmtk_dev *bdev, struct btmtk_tasar *pTasar, struct tasar_scenrio_ctrl rScenrio);
void btmtk_tasar_update_reg(struct btmtk_dev *bdev, struct btmtk_tasar *pTasar, struct tasar_scenrio_ctrl rScenrio)
{
	uint32_t u4TblIdx = TASAR_COUNTRY_TBL_SIZE;
	bool is_reg_updated = false;

	if (!pTasar) {
		BTMTK_WARN("%s: pTasar null", __func__);
		return;
	}

	BTMTK_INFO("%s: change reg:%d/CC:0x%x/Eci:%d to [reg:%u/CC:0x%x/Eci:%u] [%s]",
		__func__,
		pTasar->rTasarScenrio.u4RegTblIndex,
		pTasar->rTasarScenrio.u2CountryCode,
		pTasar->rTasarScenrio.u4Eci,
		rScenrio.u4RegTblIndex,
		rScenrio.u2CountryCode,
		rScenrio.u4Eci,
		rScenrio.eMethod == TASAR_CONTROL_METHOD_REG ? "by REG" : "by Country");

	if (rScenrio.eMethod == TASAR_CONTROL_METHOD_COUNTRY) {
		if(pTasar->rTasarScenrio.u2CountryCode != rScenrio.u2CountryCode) {
			/* find REG number */
			u4TblIdx = btmtk_tasar_search_reg(rScenrio);
			if (u4TblIdx >= TASAR_COUNTRY_TBL_SIZE) {
				BTMTK_WARN("%s: no match country group REG, return ", __func__);
				return;
			}
		}
	} else if (rScenrio.eMethod == TASAR_CONTROL_METHOD_REG){
		u4TblIdx = rScenrio.u4RegTblIndex;
	} else {
		BTMTK_WARN("%s: unknown update method", __func__);
		return;
	}

	if (u4TblIdx >= TASAR_COUNTRY_TBL_SIZE) {
		BTMTK_INFO("%s: u4TblIdx invalid, skip", __func__);
		return;
	}

	/* update reg related config */
	if (u4TblIdx != pTasar->rTasarScenrio.u4RegTblIndex) {
		/* get country group config */
		if(btmtk_tasar_update_config(pTasar, g_rTasarCountryTbl[u4TblIdx].ucFileName)) {
			/* update countrycode & group table indx */
			pTasar->rTasarScenrio.u4RegTblIndex = u4TblIdx;
			pTasar->rTasarScenrio.u2CountryCode = rScenrio.u2CountryCode;
			/* send one shot para cmd */
			btmtk_tasar_init_para_cmd(bdev, pTasar);
			is_reg_updated = true;
		} else {
			BTMTK_WARN("%s: update config fail", __func__);
			return;
		}
	} else
		BTMTK_INFO("%s: REG no change", __func__);

	/* update ECI */
	btmtk_tasar_update_eci(bdev, pTasar, rScenrio.u4Eci);

	/* enable tasar */
	if (is_reg_updated)
		btmtk_tasar_enable_cmd(bdev, pTasar);

	BTMTK_DBG("%s: update reg:%d/CC:0x%x/Eci:%d",
		__func__,
		pTasar->rTasarScenrio.u4RegTblIndex,
		pTasar->rTasarScenrio.u2CountryCode,
		pTasar->rTasarScenrio.u4Eci);
}

// API for host
int btmtk_set_tasar_from_host(struct btmtk_dev *bdev, unsigned short int countryCode, unsigned int eci) {


	/* During a BT on period, tasar can only be enabled once.
	 * Afterwards, only ECI can be modified, and REG can not be modified.
	 */
	struct tasar_scenrio_ctrl rScenrio = {0};

	if (!bdev) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

	rScenrio.u2CountryCode = countryCode;
	rScenrio.u4Eci = eci;
	rScenrio.eMethod = TASAR_CONTROL_METHOD_COUNTRY;
	btmtk_tasar_update_reg(bdev, &g_tasar, rScenrio);

	return 0;
}

int btmtk_set_tasar_from_md(struct btmtk_dev *bdev) {
	unsigned long flags;
	struct tasar_scenrio_ctrl rScenrio;

	if (!bdev) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

	if (atomic_read(&bdev->host_bt_state) == 0) {
		BTMTK_INFO("%s: host BT not on yet (UDS BT on), not send cmd", __func__);
		return 0;
	}

	/* copy mdTasarScenrio under lock, then use local copy */
	spin_lock_irqsave(&md_tasar_lock, flags);
	mdTasarScenrio.eMethod = TASAR_CONTROL_METHOD_REG;
	rScenrio = mdTasarScenrio;
	spin_unlock_irqrestore(&md_tasar_lock, flags);

	btmtk_tasar_update_reg(bdev, &g_tasar, rScenrio);
	return 0;
}

#if (CFG_SUPPORT_MD_CCCI_IDC == 1)
void btmtk_ccci_idc_noti_md_work(struct work_struct *work)
{
	struct ccci_ctrl_msg_t idc_ccci_ctrl_msg = {0};
	int port_id = -1;
	int ret = 0;

	if (g_sbdev == NULL) {
		BTMTK_WARN("%s: g_sbdev is NULL", __func__);
		return;
	}

	if (g_sbdev->chip_id == 0x6639) {
		BTMTK_INFO("%s: 0x6639 not support", __func__);
		return;
	}

	port_id = mtk_ccci_request_port(CCCI_IDC_BT_PORT_NAME);

	if (port_id < 0) {
		BTMTK_WARN("%s: mtk_ccci_request_port '%s' not found, ret[%d]",
			__func__, CCCI_IDC_BT_PORT_NAME, port_id);
		return;
	}

	/* fill msg */
	idc_ccci_ctrl_msg.source_id = 1;	/* wifi: 0, bt: 1 */
	idc_ccci_ctrl_msg.msg_id = 0;
	idc_ccci_ctrl_msg.buf_len = 1;
	idc_ccci_ctrl_msg.buf[0] = atomic_read(&g_sbdev->host_bt_state);

	ret = mtk_ccci_send_data(port_id, (char *)&idc_ccci_ctrl_msg, sizeof(idc_ccci_ctrl_msg));

	if (ret < 0) {
		bool result = schedule_delayed_work(&g_sbdev->ccci_idc_md_work, msecs_to_jiffies(1000));
		BTMTK_WARN("%s: mtk_ccci_send_data on_off[%d] fail, ret[%d], retry result[%d]",
			__func__, atomic_read(&g_sbdev->host_bt_state), ret, result);
	} else
		BTMTK_INFO("%s: mtk_ccci_send_data on_off[%d] OK", __func__, atomic_read(&g_sbdev->host_bt_state));

	ret = mtk_ccci_release_port(port_id);
	if (ret < 0)
		BTMTK_WARN("%s: mtk_ccci_release_port %s fail, ret[%d]",
			__func__, CCCI_IDC_BT_PORT_NAME, ret);
}
#endif

int btmtk_send_tasar_evt_to_host(struct btmtk_dev *bdev)
{
	struct sk_buff *skb = NULL;
	u8 tasar_event[] = {0x04, 0x0E, 0x04, 0x01, 0x2D, 0xFC, 0x00};
	int event_len = sizeof(tasar_event);

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	BTMTK_DBG_DEV(bdev, "%s", __func__);

	skb = alloc_skb(event_len + BT_SKB_RESERVE, GFP_KERNEL);
	if (skb == NULL) {
		BTMTK_ERR_DEV(bdev, "%s allocate skb failed!!", __func__);
	} else {
		/* send to RX buffer instead of hci driver */
		skb_reserve(skb, BT_SKB_RESERVE);
		hci_skb_pkt_type(skb) = tasar_event[0];
		skb->len = event_len - 1;
		memcpy(skb->data, &tasar_event[1], skb->len);

		BTMTK_INFO_RAW(bdev, skb->data, skb->len, "%s: ", __func__);
		skb_queue_tail(&bdev->rx_q, skb);
		queue_work(bdev->workqueue, &bdev->rx_work);
	}
	return 0;
}

#if (CFG_SUPPORT_TASAR_MD_INFO == 1)

static void btmtk_ccci_coux_open_port(struct btmtk_dev *bdev) {
	int ret = 0;

	if (bdev == NULL) {
		BTMTK_WARN("%s: bdev is NULL", __func__);
		return;
	}

	if (bdev->ccci_coux_port_id >= 0)
		return;

	if (!bdev->ccci_coux_en) {
		BTMTK_WARN("%s: ccci_coux_en not support", __func__);
		bdev->is_ccci_coux_port_opened = false;
		return;
	}

	bdev->ccci_coux_port_id = mtk_ccci_request_port(CCCI_COUX_BT_PORT_NAME);
	if (bdev->ccci_coux_port_id < 0) {
		BTMTK_WARN("%s: mtk_ccci_request_port '%s' not found, ret[%d]",
			__func__, CCCI_COUX_BT_PORT_NAME, g_sbdev->ccci_coux_port_id);
		return;
	}

	ret = mtk_ccci_open_port(bdev->ccci_coux_port_id);
	if (ret < 0) {
		BTMTK_WARN("%s: mtk_ccci_open_port '%s' fail, ret[%d]",
			__func__, CCCI_COUX_BT_PORT_NAME, ret);
		bdev->is_ccci_coux_port_opened = false;
		return;
	}

	bdev->is_ccci_coux_port_opened = true;
}

static void btmtk_ccci_coux_close_port(struct btmtk_dev *bdev) {
	int ret = 0;

	if (bdev == NULL) {
		BTMTK_WARN("%s: bdev is NULL", __func__);
		return;
	}

	if (bdev->ccci_coux_port_id < 0)
		return;

	if (!bdev->is_ccci_coux_port_opened) {
		BTMTK_WARN("%s: '%s' already closed", __func__, CCCI_COUX_BT_PORT_NAME);
		return;
	}

	ret = mtk_ccci_release_port(bdev->ccci_coux_port_id);

	if (ret < 0) {
		BTMTK_WARN("%s: mtk_ccci_release_port '%s' fail, ret[%d]",
			__func__, CCCI_COUX_BT_PORT_NAME, ret);
		return;
	}

	bdev->is_ccci_coux_port_opened = false;
}


static void btmtk_ccci_coux_noti_md_work(struct work_struct *work)
{
	int ret = 0;
	struct conn_tasar_fw_info local_fw_info ={0};

	if (g_sbdev == NULL) {
		BTMTK_WARN("%s: g_sbdev is NULL", __func__);
		return;
	}

	btmtk_ccci_coux_open_port(g_sbdev);

	if (g_sbdev->ccci_coux_port_id < 0)
	   return;

	if (!g_sbdev->ccci_coux_flag) {
		BTMTK_WARN("%s: ccci_coux_flag is zero, skip", __func__);
		return;
	}

	BTMTK_INFO("%s: ccci_coux_flag[%lu]", __func__, g_sbdev->ccci_coux_flag);

	/* get connsys info */
	conn_tasar_fw_info_op(CONN_TASAR_OP_GET, CONN_TASAR_DRV_BT, &local_fw_info);

	/* notify md on/off info */
	if (test_bit(CONN_TASAR_CCCI_MSG_ON_OFF, &g_sbdev->ccci_coux_flag)) {
		struct ccci_coux_ctrl_msg_t ccci_coux_ctrl_msg = {0};

		/* fill ccci md connsys on_off info */
		ccci_coux_ctrl_msg.msg_id = COUX_MSG_TASAR;
		ccci_coux_ctrl_msg.buf_len = COUX_MSG_ON_OFF_LEN;
		ccci_coux_ctrl_msg.buf[0] = CONN_TASAR_CCCI_MSG_ON_OFF;
		ccci_coux_ctrl_msg.buf[1] = local_fw_info.conn_info_invalid_flag;
		ccci_coux_ctrl_msg.buf[2] = atomic_read(&g_sbdev->host_bt_state);
		ccci_coux_ctrl_msg.buf[3] = local_fw_info.conn_used_scf & 0xFF;
		ccci_coux_ctrl_msg.buf[4] = (local_fw_info.conn_used_scf >> 8) & 0xFF;
		ccci_coux_ctrl_msg.buf[5] = local_fw_info.conn_time_win;

		ret = mtk_ccci_send_data(g_sbdev->ccci_coux_port_id, (char *)&ccci_coux_ctrl_msg, sizeof(ccci_coux_ctrl_msg));
		/* if success, clear bit */
		if (ret >= 0)
			clear_bit(CONN_TASAR_CCCI_MSG_ON_OFF, &g_sbdev->ccci_coux_flag);
		BTMTK_INFO("%s: mtk_ccci_send_data on_off[%d], ret[%d]", __func__, atomic_read(&g_sbdev->host_bt_state), ret);
	}

	/* notify md boot info */
	if (test_bit(CONN_TASAR_CCCI_MSG_BOOT, &g_sbdev->ccci_coux_flag)) {
		struct ccci_coux_ctrl_msg_t ccci_coux_ctrl_msg = {0};

		/* fill ccci md boot info */
		ccci_coux_ctrl_msg.msg_id = COUX_MSG_TASAR;
		ccci_coux_ctrl_msg.buf_len = COUX_MSG_BOOT_LEN;
		ccci_coux_ctrl_msg.buf[0] = CONN_TASAR_CCCI_MSG_BOOT;
		ccci_coux_ctrl_msg.buf[1] = local_fw_info.conn_info_invalid_flag;
		ccci_coux_ctrl_msg.buf[2] = local_fw_info.conn_total_scf & 0xFF;
		ccci_coux_ctrl_msg.buf[3] = (local_fw_info.conn_total_scf >> 8) & 0xFF;
		ccci_coux_ctrl_msg.buf[4] = local_fw_info.conn_off_epoch_time & 0xFF;
		ccci_coux_ctrl_msg.buf[5] = (local_fw_info.conn_off_epoch_time >> 8) & 0xFF;
		ccci_coux_ctrl_msg.buf[6] = (local_fw_info.conn_off_epoch_time >> 16) & 0xFF;
		ccci_coux_ctrl_msg.buf[7] = (local_fw_info.conn_off_epoch_time >> 24) & 0xFF;
		ccci_coux_ctrl_msg.buf[8] = (local_fw_info.conn_off_epoch_time >> 32) & 0xFF;
		ccci_coux_ctrl_msg.buf[9] = (local_fw_info.conn_off_epoch_time >> 40) & 0xFF;
		ccci_coux_ctrl_msg.buf[10] = (local_fw_info.conn_off_epoch_time >> 48) & 0xFF;
		ccci_coux_ctrl_msg.buf[11] = (local_fw_info.conn_off_epoch_time >> 56) & 0xFF;

		ret = mtk_ccci_send_data(g_sbdev->ccci_coux_port_id, (char *)&ccci_coux_ctrl_msg, sizeof(ccci_coux_ctrl_msg));
		/* if success, clear bit */
		if (ret >= 0)
			clear_bit(CONN_TASAR_CCCI_MSG_BOOT, &g_sbdev->ccci_coux_flag);
		BTMTK_INFO("%s: mtk_ccci_send_data boot msg, ret[%d]", __func__, ret);
	}

	if (ret < 0) {
		bool result = schedule_delayed_work(&g_sbdev->ccci_coux_md_work, msecs_to_jiffies(1000));
		BTMTK_WARN("%s: mtk_ccci_send_data fail, schedule ret[%d]", __func__, result);
	}

}

static int btmtk_tasar_set_fw_info_cmd(struct btmtk_dev *bdev) {


	u8 cmd[] = { 0x01, 0x2D, 0xFC, 0x11,
				 0x12,				// [4] sub opcode
				 0x01,				// [5] Invalid flag
				 0x00, 0x00, 0x00, 0x00,	// [6-9] delta time latest conn off
				 0x00, 0x00,			// [10-11] wifi used scf
				 0x00, 0x00,			// [12-13] wifi get scf
				 0x00, 0x00,			// [14-15] bt used scf
				 0x00, 0x00,			// [16-17] bt get scf
				 0x00, 0x00,			// [18-19] connsys total scf
				 0x00};				// [20] connsys time window
	u8 evt[] = {0x04, 0x0E, 0x04, 0x01, 0x2D, 0xFC};
	int ret = 0;
	struct conn_tasar_fw_info local_fw_info ={0};

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	if (atomic_read(&bdev->dynamic_fwdl_start)) {
		BTMTK_INFO("%s: fw doing re-download, skip", __func__);
		return -1;
	}

	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

#if (CFG_SUPPORT_TASAR_MD_INFO == 1)
	set_bit(CONN_TASAR_CCCI_MSG_ON_OFF, &bdev->ccci_coux_flag);
	schedule_delayed_work(&bdev->ccci_coux_md_work, 0);
#endif // CFG_SUPPORT_TASAR_MD_INFO

	/* get the latest info */
	conn_tasar_fw_info_op(CONN_TASAR_OP_GET, CONN_TASAR_DRV_BT, &local_fw_info);

	/* fill connsys info (big endian) */
	cmd[5] = local_fw_info.conn_info_invalid_flag;

	cmd[6] = (u8)((local_fw_info.delta_t_latest_conn_off >> 24) & 0xFF);
	cmd[7] = (u8)((local_fw_info.delta_t_latest_conn_off >> 16) & 0xFF);
	cmd[8] = (u8)((local_fw_info.delta_t_latest_conn_off >> 8) & 0xFF);
	cmd[9] = (u8)((local_fw_info.delta_t_latest_conn_off) & 0xFF);

	cmd[10] = (local_fw_info.wifi_used_scf >> 8) & 0xFF;
	cmd[11] = (local_fw_info.wifi_used_scf) & 0xFF;

	cmd[12] = (local_fw_info.wifi_get_scf >> 8) & 0xFF;
	cmd[13] = (local_fw_info.wifi_get_scf) & 0xFF;

	cmd[14] = (local_fw_info.bt_used_scf >> 8) & 0xFF;
	cmd[15] = (local_fw_info.bt_used_scf) & 0xFF;

	cmd[16] = (local_fw_info.bt_get_scf >> 8) & 0xFF;
	cmd[17] = (local_fw_info.bt_get_scf) & 0xFF;

	cmd[18] = (local_fw_info.conn_total_scf >> 8) & 0xFF;
	cmd[19] = (local_fw_info.conn_total_scf) & 0xFF;

	cmd[20] = local_fw_info.conn_time_win;

	BTMTK_INFO_RAW(bdev, cmd, sizeof(cmd), "%s:", __func__);

	ret = btmtk_main_send_cmd(bdev,
			cmd, sizeof(cmd), evt, sizeof(evt),
			DELAY_TIMES, RETRY_TIMES, BTMTK_TX_PKT_SEND_NO_ASSERT, CMD_NO_NEED_FILTER);

	if (ret < 0) {
		BTMTK_WARN("%s fail, ret[%d]", __func__, ret);
		return ret;
	}

	/* event status */
	if (bdev->io_buf && bdev->io_buf[6] != 0x00) {
		BTMTK_WARN("%s Rejected by fw, disable tasar connsy feature this time", __func__);
		bdev->is_tasar_connsys_disable = true;
		return 0;
	}

	bdev->is_tasar_connsys_disable = false;
	return ret;
}

static int btmtk_tasar_query_fw_info_cmd(struct btmtk_dev *bdev) {


	u8 cmd[] = { 0x01, 0x2D, 0xFC, 0x01,
				 0x13};			// [4] sub opcode
	u8 evt[] = {0x04, 0x0E, 0x10, 0x01, 0x2D, 0xFC};
	int ret = 0, invalid_val = 0;
	struct conn_tasar_fw_info local_fw_info ={0};

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	if (bdev->is_tasar_connsys_disable) {
		BTMTK_INFO("%s: not support", __func__);
		return 0;
	}

	if (atomic_read(&bdev->dynamic_fwdl_start)) {
		BTMTK_INFO("%s: fw doing re-download, skip", __func__);
		return -1;
	}

	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

	BTMTK_INFO_RAW(bdev, cmd, sizeof(cmd), "%s:", __func__);

	ret = btmtk_main_send_cmd(bdev,
			cmd, sizeof(cmd), evt, sizeof(evt),
			DELAY_TIMES, RETRY_TIMES, BTMTK_TX_PKT_SEND_NO_ASSERT, CMD_NO_NEED_FILTER);

	if (ret < 0) {
		BTMTK_WARN("%s fail, ret[%d]", __func__, ret);
		invalid_val = 1;
	}

	/* event status */
	if (!bdev->io_buf || bdev->io_buf[6] != 0x00) {
		BTMTK_WARN("%s Rejected by fw", __func__);
		invalid_val = 1;
	}

	if (!invalid_val) {
		/* update var */
		local_fw_info.conn_info_invalid_flag = 0;
		local_fw_info.wifi_used_scf = ((u16)bdev->io_buf[8] << 8) | (u16)bdev->io_buf[9];
		local_fw_info.wifi_get_scf = ((u16)bdev->io_buf[10] << 8) | (u16)bdev->io_buf[11];
		local_fw_info.bt_used_scf = ((u16)bdev->io_buf[12] << 8) | (u16)bdev->io_buf[13];
		local_fw_info.bt_get_scf = ((u16)bdev->io_buf[14] << 8) | (u16)bdev->io_buf[15];
		local_fw_info.conn_total_scf = ((u16)bdev->io_buf[16] << 8) | (u16)bdev->io_buf[17];
		local_fw_info.conn_time_win = bdev->io_buf[18];
	} else {
		/* invalid case */
		memset(&local_fw_info, 0, sizeof(struct conn_tasar_fw_info));
		local_fw_info.conn_info_invalid_flag = 1;
	}

	/* update to tasar driver */
	conn_tasar_fw_info_op(CONN_TASAR_OP_SET, CONN_TASAR_DRV_BT, &local_fw_info);

	set_bit(CONN_TASAR_CCCI_MSG_ON_OFF, &bdev->ccci_coux_flag);
	schedule_delayed_work(&bdev->ccci_coux_md_work, 0);

	return ret;
}

static int btmtk_tasar_set_md_info_cmd(struct btmtk_dev *bdev) {


	u8 cmd[] = { 0x01, 0x2D, 0xFC, 0x0A,
				 0x14,				// [4] sub opcode
				 0x01,				// [5] invalid flag
				 0x00,				// [6] md status
				 0x00, 0x00,		// [7-8] md used scf
				 0x00,				// [9] md time window
				 0x00, 0x00, 0x00, 0x00};	// [10-13] delta time md off
	u8 evt[] = {0x04, 0x0E, 0x04, 0x01, 0x2D, 0xFC};
	int ret = 0;
	struct conn_tasar_md_ccci_info local_md_info ={0};

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	if (bdev->is_tasar_connsys_disable) {
		BTMTK_INFO("%s: not support", __func__);
		return 0;
	}

	if (atomic_read(&bdev->dynamic_fwdl_start)) {
		BTMTK_INFO("%s: fw doing re-download, skip", __func__);
		return -1;
	}

	if (btmtk_get_chip_state(bdev) != BTMTK_STATE_WORKING) {
		BTMTK_INFO("%s: bt already closed, not send cmd", __func__);
		return 0;
	}

	/* get the latest info */
	conn_tasar_md_info_op(CONN_TASAR_OP_GET, CONN_TASAR_DRV_BT, &local_md_info);

	/* fill md info */
	cmd[5] = local_md_info.md_info_invalid_flag;

	cmd[6] = local_md_info.md_status;

	cmd[7] = (local_md_info.md_used_scf >> 8) & 0xFF;
	cmd[8] = (local_md_info.md_used_scf) & 0xFF;

	cmd[9] = local_md_info.md_time_win;

	cmd[10] = (u8)((local_md_info.delta_t_md_off >> 24) & 0xFF);
	cmd[11] = (u8)((local_md_info.delta_t_md_off >> 16) & 0xFF);
	cmd[12] = (u8)((local_md_info.delta_t_md_off >> 8) & 0xFF);
	cmd[13] = (u8)((local_md_info.delta_t_md_off) & 0xFF);

	BTMTK_INFO_RAW(bdev, cmd, sizeof(cmd), "%s:", __func__);

	ret = btmtk_main_send_cmd(bdev,
			cmd, sizeof(cmd), evt, sizeof(evt),
			DELAY_TIMES, RETRY_TIMES, BTMTK_TX_PKT_SEND_NO_ASSERT, CMD_NO_NEED_FILTER);
	if (ret < 0) {
		BTMTK_WARN("%s fail, ret[%d]", __func__, ret);
		return ret;
	}

	/* event status */
	if (bdev->io_buf[6] != 0x00) {
		BTMTK_WARN("%s Rejected by fw.", __func__);
		return 0;
	}

	return ret;
}

static int btmtk_tasar_noti_cb(int reason)
{
	BTMTK_INFO("%s: reason[%d]", __func__, reason);

	if (reason == CONN_CB_UPDATE_BOOT_INFO) {
		/* notify md boot info */
		set_bit(CONN_TASAR_CCCI_MSG_BOOT, &g_sbdev->ccci_coux_flag);
		schedule_delayed_work(&g_sbdev->ccci_coux_md_work, 0);
	} else if (reason == CONN_CB_GET_SHUTDOWN_INFO) {
		return btmtk_tasar_query_fw_info_cmd(g_sbdev);
	}
	return 0;
}

static int btmtk_ccci_coux_msg_parse_and_update(struct btmtk_dev *bdev, struct ccci_coux_ctrl_msg_t* msg)
{

	struct conn_tasar_md_ccci_info local_md_info = {0};
	uint8_t md_msg_type;
	unsigned long flags;

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}
	if (msg == NULL) {
		BTMTK_ERR("%s: msg is NULL", __func__);
		return -1;
	}

	BTMTK_INFO("%s: msg_id[%d] md_msg[%d] buf_len[%d] buf[0]=0x%x buf[1]=0x%x",
			__func__, msg->msg_id, msg->buf[0], msg->buf_len,
			msg->buf[0], msg->buf[1]);

	if (msg->msg_id == COUX_MSG_TASAR) {
		md_msg_type = msg->buf[0];

		if (md_msg_type == CONN_TASAR_CCCI_MSG_ON_OFF) {

			if (msg->buf_len < COUX_MSG_ON_OFF_LEN) {
				BTMTK_WARN("%s: on_off buf_len[%d] error", __func__, msg->buf_len);
				return -1;
			}

			local_md_info.md_msg = msg->buf[0];
			local_md_info.md_info_invalid_flag = msg->buf[1];
			local_md_info.md_status = msg->buf[2];
			local_md_info.md_used_scf  = msg->buf[3] | (msg->buf[4] << 8);
			local_md_info.md_time_win  = msg->buf[5];

			/* update md info tasar driver */
			conn_tasar_md_info_op(CONN_TASAR_OP_SET, CONN_TASAR_DRV_BT, &local_md_info);

			/* update to fw */
			btmtk_tasar_set_md_info_cmd(bdev);

		} else if (md_msg_type == CONN_TASAR_CCCI_MSG_BOOT) {
			if (msg->buf_len < COUX_MSG_BOOT_LEN) {
				BTMTK_WARN("%s: boot buf_len[%d] error", __func__, msg->buf_len);
				return -1;
			}

			local_md_info.md_msg = msg->buf[0];
			local_md_info.md_info_invalid_flag  = msg->buf[1];
			/* transfer from conn_used_scf to md_used_scf */
			local_md_info.md_used_scf = 0x8000 - (msg->buf[2] | (msg->buf[3] << 8));
			local_md_info.md_off_epoch_time =
				((uint64_t)msg->buf[4])       |
				((uint64_t)msg->buf[5] << 8)  |
				((uint64_t)msg->buf[6] << 16) |
				((uint64_t)msg->buf[7] << 24) |
				((uint64_t)msg->buf[8] << 32) |
				((uint64_t)msg->buf[9] << 40) |
				((uint64_t)msg->buf[10] << 48) |
				((uint64_t)msg->buf[11] << 56);

			/* update reg/eci from md boot info */
			spin_lock_irqsave(&md_tasar_lock, flags);
			mdTasarScenrio.u4RegTblIndex = msg->buf[12];
			mdTasarScenrio.u4Eci = msg->buf[13];
			spin_unlock_irqrestore(&md_tasar_lock, flags);

			btmtk_set_tasar_from_md(bdev);

			/* update md info tasar driver */
			conn_tasar_md_info_op(CONN_TASAR_OP_SET, CONN_TASAR_DRV_BT, &local_md_info);

			/* update to fw */
			btmtk_tasar_set_md_info_cmd(bdev);

		} else if (md_msg_type == CONN_TASAR_CCCI_MSG_REG) {
			if (msg->buf_len < 2) {
				BTMTK_WARN("%s: CCCI_MSG_REG buf_len[%d] error", __func__, msg->buf_len);
				return -1;
			}

			/* only update reg */
			spin_lock_irqsave(&md_tasar_lock, flags);
			mdTasarScenrio.u4RegTblIndex = msg->buf[1];
			spin_unlock_irqrestore(&md_tasar_lock, flags);

			btmtk_set_tasar_from_md(bdev);
		} else if (md_msg_type == CONN_TASAR_CCCI_MSG_ECI) {
			if (msg->buf_len < 2) {
				BTMTK_WARN("%s: CCCI_MSG_ECI buf_len[%d] error", __func__, msg->buf_len);
				return -1;
			}

			/* only update eci */
			spin_lock_irqsave(&md_tasar_lock, flags);
			mdTasarScenrio.u4Eci = msg->buf[1];
			spin_unlock_irqrestore(&md_tasar_lock, flags);

			btmtk_set_tasar_from_md(bdev);
		} else {
			BTMTK_INFO("%s: md_msg_type[%d] not support", __func__, md_msg_type);
			return -1;
		}
	} else {
		BTMTK_INFO("%s: msg_id[%d] not support", __func__, msg->msg_id);
		return -1;
	}

	return 0;
}

static int btmtk_ccci_coux_rx_thread(void *data)
{
	bool was_frozen = false;
	struct btmtk_dev *bdev = data;
	int retry_cnt = 0;

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	atomic_set(&bdev->ccci_coux_rx_thread_status, 1);

	do {
		int ret = 0;
		struct ccci_coux_ctrl_msg_t ccci_coux_ctrl_msg = {0};

		if (kthread_should_stop()) {
			BTMTK_WARN("%s: thread is stopped, break", __func__);
			break;
		}

		/* retry open ccci coux port */
		if (bdev->ccci_coux_port_id < 0) {
			if (!bdev->ccci_coux_en) {
				BTMTK_WARN("%s: ccci_coux_en not support, exit", __func__);
				break;
			}

			btmtk_ccci_coux_open_port(bdev);
			if (bdev->ccci_coux_port_id < 0) {
				if (retry_cnt == TX_THREAD_RETRY) {
					BTMTK_ERR("%s: retry %d times failed, stop thread", __func__, TX_THREAD_RETRY);
					break;
				}
				retry_cnt++;
				msleep(1000);
				continue;
			}
		}

		ret = mtk_ccci_read_data(bdev->ccci_coux_port_id, (char *)&ccci_coux_ctrl_msg, sizeof(ccci_coux_ctrl_msg));

		if (ret < 0) {
			BTMTK_WARN("%s: mtk_ccci_read_data '%s' failed, ccci_coux_port_id[%d], ret[%d], retry_cnt[%d]",
				__func__, CCCI_COUX_BT_PORT_NAME, bdev->ccci_coux_port_id, ret, retry_cnt);
			if (retry_cnt == TX_THREAD_RETRY) {
				BTMTK_ERR("%s: retry %d times failed, stop thread", __func__, TX_THREAD_RETRY);
				break;
			}
			retry_cnt++;
			msleep(1000);
			continue;
		}

		/* parsing msg & update to tasar driver & fw */
		btmtk_ccci_coux_msg_parse_and_update(bdev, &ccci_coux_ctrl_msg);

	} while (!kthread_freezable_should_stop(&was_frozen));

	atomic_set(&bdev->ccci_coux_rx_thread_status, 0);
	BTMTK_INFO("%s end", __func__);
	return 0;
}


static int btmtk_ccci_coux_rx_thread_start(struct btmtk_dev *bdev)
{
	int i = 0;

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	if (!bdev->ccci_coux_en) {
		BTMTK_INFO("%s: ccci_coux_en is disabled, skip creating rx thread", __func__);
		return 0;
	}

	BTMTK_DBG("%s start", __func__);

	if (!atomic_read(&bdev->ccci_coux_rx_thread_status)) {
		bdev->ccci_coux_rx_task = kthread_run(btmtk_ccci_coux_rx_thread,
						bdev, "btmtk_ccci_coux_rx_thread");
		if (IS_ERR(bdev->ccci_coux_rx_task)) {
			BTMTK_ERR("%s create tx thread FAILED", __func__);
			return -1;
		}
		/* change priority from 120 to 115 */
		set_user_nice(bdev->ccci_coux_rx_task, -5);

		while (!atomic_read(&bdev->ccci_coux_rx_thread_status) && i < TX_THREAD_RETRY) {
			BTMTK_INFO("%s: wait btmtk_ccci_coux_rx_thread start, retry[%d]", __func__, i);
			usleep_range(2000, 2100);
			i++;
			if (i == TX_THREAD_RETRY - 1) {
				BTMTK_INFO("%s: wait btmtk_ccci_coux_rx_thread start failed", __func__);
				return -1;
			}
		}

		BTMTK_INFO("%s started", __func__);
	} else {
		BTMTK_INFO("%s already running", __func__);
	}

	return 0;
}

static int btmtk_ccci_coux_rx_thread_exit(struct btmtk_dev *bdev)
{
	int i = 0;

	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return -1;
	}

	BTMTK_DBG("%s start", __func__);

	if (!IS_ERR(bdev->ccci_coux_rx_task) && atomic_read(&bdev->ccci_coux_rx_thread_status)) {
		kthread_stop(bdev->ccci_coux_rx_task);

		while (atomic_read(&bdev->ccci_coux_rx_thread_status) && i < TX_THREAD_RETRY) {
			BTMTK_INFO("%s: wait btmtk_ccci_coux_rx_thread stop, retry[%d]", __func__, i);
			usleep_range(2000, 2100);
			i++;
			if (i == TX_THREAD_RETRY - 1) {
				BTMTK_INFO("%s: wait btmtk_ccci_coux_rx_thread stop failed", __func__);
				break;
			}
		}
	}

	BTMTK_INFO("%s done", __func__);
	return 0;
}

void btmtk_tasar_setting_for_bt_on(struct btmtk_dev *bdev)
{
	btmtk_tasar_set_fw_info_cmd(bdev);
	btmtk_tasar_set_md_info_cmd(bdev);
}

void btmtk_tasar_setting_for_bt_off(struct btmtk_dev *bdev)
{
	btmtk_tasar_query_fw_info_cmd(bdev);
}

void btmtk_tasar_setting_for_init(struct btmtk_dev *bdev)
{
	if (bdev == NULL) {
		BTMTK_ERR("%s: bdev is NULL", __func__);
		return;
	}

	/* init ccci coux flag */
	bdev->ccci_coux_flag = 0;
	bdev->ccci_coux_port_id = -1;
	bdev->is_tasar_connsys_disable = false;
	bdev->is_ccci_coux_port_opened = false;
	/* register tasar driver notification callback */
	conn_tasar_register_callback(CONN_TASAR_DRV_BT, btmtk_tasar_noti_cb);
	/* BT CCCI to MD */
	INIT_DELAYED_WORK(&bdev->ccci_coux_md_work, btmtk_ccci_coux_noti_md_work);
	/* MD CCCI to BT */
	btmtk_ccci_coux_rx_thread_start(bdev);
}

void btmtk_tasar_setting_for_deinit(struct btmtk_dev *bdev)
{
	btmtk_ccci_coux_rx_thread_exit(bdev);
	btmtk_ccci_coux_close_port(bdev);
}

#endif // CFG_SUPPORT_TASAR_MD_INFO
