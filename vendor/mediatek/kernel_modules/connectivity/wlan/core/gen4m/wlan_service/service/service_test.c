// SPDX-License-Identifier: BSD-2-Clause
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#include "service_test.h"

/*****************************************************************************
 *	Internal functions
 *****************************************************************************/

/* Helper function for error logging */
static inline void log_serv_error(const char *func_name, s_int32 err_code)
{
	if (err_code)
		SERV_LOG(SERV_DBG_CAT_TEST, SERV_DBG_LVL_ERROR,
			("%s: err=0x%08x\n", func_name, err_code));
}

static s_int32 mt_serv_init_op(struct test_operation *ops)
{
	ops->op_set_tx_path = mt_op_set_tx_path;
	ops->op_set_rx_path = mt_op_set_rx_path;
	ops->op_set_cfg_on_off = mt_op_set_cfg_on_off;
	ops->op_log_on_off = mt_op_log_on_off;
	ops->op_dbdc_tx_tone = mt_op_dbdc_tx_tone;
	ops->op_dbdc_continuous_tx = mt_op_dbdc_continuous_tx;
	ops->op_get_tx_info = mt_op_get_tx_info;
	ops->op_get_antswap_capability = mt_op_get_antswap_capability;
	ops->op_set_antswap = mt_op_set_antswap;
	ops->op_set_rx_filter_pkt_len = mt_op_set_rx_filter_pkt_len;
	ops->op_set_freq_offset = mt_op_set_freq_offset;
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	ops->op_set_freq_offset_C2 = mt_op_set_freq_offset_C2;
#endif
	ops->op_set_test_mode_start = mt_op_set_test_mode_start;
	ops->op_set_test_mode_abort = mt_op_set_test_mode_abort;
	ops->op_start_tx = mt_op_start_tx;
	ops->op_stop_tx = mt_op_stop_tx;
	ops->op_start_rx = mt_op_start_rx;
	ops->op_stop_rx = mt_op_stop_rx;
	ops->op_set_channel = mt_op_set_channel;
	ops->op_set_tx_content = mt_op_set_tx_content;
	ops->op_set_tmr = mt_op_set_tmr;
	ops->op_set_preamble = mt_op_set_preamble;
	ops->op_set_rate = mt_op_set_rate;
	ops->op_set_system_bw = mt_op_set_system_bw;
	ops->op_set_per_pkt_bw = mt_op_set_per_pkt_bw;
	ops->op_reset_txrx_counter = mt_op_reset_txrx_counter;
	ops->op_set_rx_vector_idx = mt_op_set_rx_vector_idx;
	ops->op_set_fagc_rssi_path = mt_op_set_fagc_rssi_path;
	ops->op_get_capability = mt_op_get_capability;
	ops->op_calibration_test_mode = mt_op_calibration_test_mode;
	ops->op_set_icap_start = mt_op_set_icap_start;
	ops->op_get_icap_status = mt_op_get_icap_status;
	ops->op_get_icap_max_data_len = mt_op_get_icap_max_data_len;
	ops->op_get_icap_data = mt_op_get_icap_data;
	ops->op_do_cal_item = mt_op_do_cal_item;
	ops->op_set_band_mode = mt_op_set_band_mode;
	ops->op_mps_start = mt_op_mps_start;
	ops->op_mps_set_nss = mt_op_mps_set_nss;
	ops->op_mps_set_per_packet_bw = mt_op_mps_set_per_packet_bw;
	ops->op_mps_set_packet_count = mt_op_mps_set_packet_count;
	ops->op_mps_set_payload_length = mt_op_mps_set_payload_length;
	ops->op_mps_set_power_gain = mt_op_mps_set_power_gain;
	ops->op_mps_set_seq_data = mt_op_mps_set_seq_data;
	ops->op_get_tx_pwr = mt_op_get_tx_pwr;
	ops->op_get_tx_default_pwr = mt_op_get_tx_default_pwr;
	ops->op_set_get_pwr_type = mt_op_set_get_pwr_type;
	ops->op_set_tx_pwr = mt_op_set_tx_pwr;
	ops->op_get_freq_offset = mt_op_get_freq_offset;
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	ops->op_get_freq_offset_C2 = mt_op_get_freq_offset_C2;
#endif
	ops->op_get_cfg_on_off = mt_op_get_cfg_on_off;
	ops->op_get_recal_cnt = mt_op_get_recal_cnt;
	ops->op_get_recal_content = mt_op_get_recal_content;
	ops->op_get_rxv_cnt = mt_op_get_rxv_cnt;
	ops->op_get_rxv_content = mt_op_get_rxv_content;
	ops->op_get_thermal_val = mt_op_get_thermal_val;
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	ops->op_set_max_pac_ext = mt_op_set_max_pac_ext;
#endif
	ops->op_set_rdd_test = mt_op_set_rdd_test;
	ops->op_get_wf_path_comb = mt_op_get_wf_path_comb;
	ops->op_get_rdd_cnt = mt_op_get_rdd_cnt;
	ops->op_get_rdd_content = mt_op_get_rdd_content;
	ops->op_get_rx_stat_band = mt_op_get_rx_stat_band;
	ops->op_get_rx_stat_path = mt_op_get_rx_stat_path;
	ops->op_get_rx_stat_user = mt_op_get_rx_stat_user;
	ops->op_get_rx_stat_comm = mt_op_get_rx_stat_comm;
	ops->op_write_mac_bbp_reg = mt_op_write_mac_bbp_reg;
	ops->op_read_bulk_mac_bbp_reg = mt_op_read_bulk_mac_bbp_reg;
	ops->op_read_bulk_rf_reg = mt_op_read_bulk_rf_reg;
	ops->op_write_bulk_rf_reg = mt_op_write_bulk_rf_reg;
	ops->op_read_bulk_eeprom = mt_op_read_bulk_eeprom;
	ops->op_write_bulk_eeprom = mt_op_write_bulk_eeprom;
	ops->op_get_free_efuse_block = mt_op_get_free_efuse_block;
	ops->op_listmode_cmd = mt_op_listmode_cmd;
	ops->op_set_efem_mode = mt_op_set_efem_mode;
	ops->op_set_tx_gain = mt_op_set_tx_gain;
	ops->op_set_etssi_gain = mt_op_set_etssi_gain;
	ops->op_get_tssi_meas_dbv = mt_op_get_tssi_meas_dbv;
	ops->op_set_ant_pwr_offset = mt_op_set_ant_pwr_offset;
	ops->op_get_sleep_check = mt_op_get_sleep_check;
	ops->op_at_cmd_get = mt_op_at_cmd_get;
	ops->op_at_cmd_set = mt_op_at_cmd_set;
	ops->op_set_channel_switch_mode = mt_op_set_channel_switch_mode;

	return SERV_STATUS_SUCCESS;
}

/*****************************************************************************
 *	Extern functions
 *****************************************************************************/
/* For test mode init of service.git */
s_int32 mt_serv_init_test(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;

#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	serv_test->test_winfo->dbdc_mode = TEST_DBDC_ENABLE;
#else
	serv_test->test_winfo->dbdc_mode = TEST_DBDC_DISABLE;
#endif /* (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1) */

	serv_test->test_winfo->hw_tx_enable = TEST_HWTX_DISABLE;

	ret = mt_serv_init_op(serv_test->test_op);

	/* Init test mode control register data struct */
	sys_ad_zero_mem(&serv_test->test_reg,
			sizeof(struct test_register));

	/* Init test mode eeprom data struct */
	sys_ad_zero_mem(&serv_test->test_eprm,
			sizeof(struct test_eeprom));

	/* Init test mode eeprom data struct */
	serv_test->ctrl_band_idx = 0;

	log_serv_error(__func__, ret);
	return ret;
}

/* For test mode exit of service.git */
s_int32 mt_serv_exit_test(struct service_test *serv_test)
{
	return SERV_STATUS_SUCCESS;
}

s_int32 mt_serv_start(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;

	ret = serv_test->test_op->op_set_test_mode_start(
		serv_test->test_winfo);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_stop(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;

	ret = serv_test->test_op->op_set_test_mode_abort(
		serv_test->test_winfo);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_channel(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_int8 ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;
	struct test_wlan_info *winfos = serv_test->test_winfo;
	struct test_operation *ops = serv_test->test_op;

	configs = &serv_test->test_config[ctrl_band_idx];

	/* set channel */
	ret = ops->op_set_channel(winfos, ctrl_band_idx, configs);
	if (ret)
		goto error;

	return ret;

error:
	SERV_LOG(SERV_DBG_CAT_TEST, SERV_DBG_LVL_ERROR,
		("%s: set channel fail, ", __func__));

	return SERV_STATUS_OSAL_NET_FAIL_SET_CHANNEL;
}

s_int32 mt_serv_set_tx_content(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;

	configs = &serv_test->test_config[ctrl_band_idx];

	ret = serv_test->test_op->op_set_tx_content(
		serv_test->test_winfo,
		ctrl_band_idx,
		configs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_tx_path(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;

	configs = &serv_test->test_config[ctrl_band_idx];

	ret = serv_test->test_op->op_set_tx_path(
		serv_test->test_winfo,
		ctrl_band_idx,
		configs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_rx_path(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;

	configs = &serv_test->test_config[ctrl_band_idx];

	ret = serv_test->test_op->op_set_rx_path(
		serv_test->test_winfo,
		ctrl_band_idx,
		configs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_start_tx(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;
	struct test_txpwr_param *pwr_param = NULL;

	configs = &serv_test->test_config[ctrl_band_idx];
	pwr_param = &configs->pwr_param;

	if (!pwr_param) {
		ret = SERV_STATUS_SERV_TEST_INVALID_NULL_POINTER;
		goto err_out;
	}

	if (configs->tx_mode < TEST_MODE_HE_SU)	{
		if (configs->mcs == 32
			&& configs->per_pkt_bw != TEST_BW_40
			&& configs->bw != TEST_BW_40) {
			ret = SERV_STATUS_SERV_TEST_INVALID_PARAM;
			SERV_LOG(SERV_DBG_CAT_TEST, SERV_DBG_LVL_ERROR,
			("%s: bandwidth must to be 40 at MCS 32\n", __func__));
			goto err_out;
		}
	}

	ret = serv_test->test_op->op_start_tx(
		serv_test->test_winfo,
		ctrl_band_idx,
		&serv_test->test_config[ctrl_band_idx]);

err_out:
	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_stop_tx(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;

	ret = serv_test->test_op->op_stop_tx(
		serv_test->test_winfo,
		ctrl_band_idx);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_start_rx(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;

	configs = &serv_test->test_config[ctrl_band_idx];

	ret = serv_test->test_op->op_start_rx(
		serv_test->test_winfo,
		ctrl_band_idx,
		configs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_stop_rx(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;

	ret = serv_test->test_op->op_stop_rx(
		serv_test->test_winfo,
		ctrl_band_idx);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_freq_offset(struct service_test *serv_test, u_int32 type)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;
	struct test_operation *ops = serv_test->test_op;
	u_int32 rf_freq_offset;

	configs = &serv_test->test_config[ctrl_band_idx];

	rf_freq_offset = configs->rf_freq_offset;

	if (type == SERV_FREQ_C1) {
		ret = ops->op_set_freq_offset(
			serv_test->test_winfo,
			rf_freq_offset,
			ctrl_band_idx);
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	} else if (type == SERV_FREQ_C2) {
		ret = ops->op_set_freq_offset_C2(
			serv_test->test_winfo,
			rf_freq_offset,
			ctrl_band_idx);
#endif
	}

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_tx_power_operation(
	struct service_test *serv_test, u_int32 item)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;
	struct test_wlan_info *winfos = serv_test->test_winfo;
	struct test_operation *ops = serv_test->test_op;
	struct test_txpwr_param *pwr_param = NULL;

	configs = &serv_test->test_config[ctrl_band_idx];
	if (!configs)
		return SERV_STATUS_SERV_TEST_INVALID_NULL_POINTER;

	pwr_param = &configs->pwr_param;
	if (!pwr_param)
		return SERV_STATUS_SERV_TEST_INVALID_NULL_POINTER;

	if (pwr_param->ant_idx >= TEST_ANT_NUM)
		goto error;

	switch (item) {
	case SERV_TEST_TXPWR_SET_PWR:
		configs->tx_pwr[pwr_param->ant_idx] = pwr_param->power;
		ret = ops->op_set_tx_pwr(
			winfos, configs, ctrl_band_idx, pwr_param);
		break;

	case SERV_TEST_TXPWR_GET_PWR:
		ret = ops->op_get_tx_pwr(
				winfos, configs, ctrl_band_idx,
				configs->channel, (u_char)pwr_param->ant_idx,
				&(pwr_param->power));
		break;

	case SERV_TEST_TXPWR_SET_PWR_INIT:
		/* TODO: */
		break;

	case SERV_TEST_TXPWR_SET_PWR_MAN:
		/* TODO: */
		break;

	case SERV_TEST_TXPWR_GET_DEFAULT_PWR:
		ret = ops->op_get_tx_default_pwr(
				winfos, configs, ctrl_band_idx,
				configs->channel, (u_char)pwr_param->ant_idx,
				(u_int32)pwr_param->country,
				(u_int32)pwr_param->feature_option,
				&(pwr_param->power));
		break;

	case SERV_TEST_TXPWR_SET_GET_PWR_TYPE:
		ret = ops->op_set_get_pwr_type(winfos, pwr_param->powertype);
		break;

	default:
		return SERV_STATUS_SERV_TEST_INVALID_PARAM;
	}

	log_serv_error(__func__, ret);
	return ret;

error:
	SERV_LOG(SERV_DBG_CAT_TEST, SERV_DBG_LVL_TRACE,
		("%s: invalid parameter for ant_idx(0x%x).\n",
		__func__, pwr_param->ant_idx));
	return SERV_STATUS_SERV_TEST_INVALID_PARAM;
}

s_int32 mt_serv_get_freq_offset(
	struct service_test *serv_test, u_int32 type, u_int32 *freq_offset)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_operation *ops;

	ops = serv_test->test_op;

	if (type == SERV_FREQ_C1) {
		ret = ops->op_get_freq_offset(
			serv_test->test_winfo,
			ctrl_band_idx,
			freq_offset);
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
	} else if (type == SERV_FREQ_C2) {
		ret = ops->op_get_freq_offset_C2(
			serv_test->test_winfo,
			ctrl_band_idx,
			freq_offset);
#endif
	}

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_cfg_on_off(
	struct service_test *serv_test,
	u_int32 type,
	u_int32 band_idx,
	u_int32 ch_band,
	u_int32 *result)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_get_cfg_on_off(
			serv_test->test_winfo,
			type,
			band_idx,
			ch_band,
			result);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_thermal_val(
	struct service_test *serv_test,
	u_char band_idx,
	u_int32 *value)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;
	struct test_operation *ops;

	configs = &serv_test->test_config[ctrl_band_idx];

	ops = serv_test->test_op;
	ret = ops->op_get_thermal_val(
			serv_test->test_winfo,
			configs,
			ctrl_band_idx,
			value);

	/* update config */
	configs->thermal_val = *value;

	log_serv_error(__func__, ret);
	return ret;
}

#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
s_int32 mt_serv_set_max_pac_ext(
	struct service_test *serv_test,
	u_int32 max_pac_ext)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_max_pac_ext(
			serv_test->test_winfo,
			max_pac_ext);

	log_serv_error(__func__, ret);
	return ret;
}
#endif

s_int32 mt_serv_set_rdd_on_off(
	struct service_test *serv_test,
	u_int32 rdd_num,
	u_int32 rdd_sel,
	u_int32 enable)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_operation *ops;
	struct test_wlan_info *winfos;

	ops = serv_test->test_op;
	winfos = serv_test->test_winfo;

	SERV_LOG(SERV_DBG_CAT_TEST, SERV_DBG_LVL_OFF,
		("%s(): ctrl_band_idx %d, enable %d\n",
		__func__, ctrl_band_idx, enable));

	if (ops->op_set_rdd_test)
		ops->op_set_rdd_test(winfos, rdd_num, rdd_sel, enable);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_icap_start(
	struct service_test *serv_test,
	struct hqa_rbist_cap_start *icap_info)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *op = serv_test->test_op;
	struct test_wlan_info *winfos = serv_test->test_winfo;

	if (op->op_set_icap_start)
		ret = op->op_set_icap_start(winfos, (u_int8 *)icap_info);
	else
		ret = SERV_STATUS_SERV_TEST_NOT_SUPPORTED;

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_icap_status(
	struct service_test *serv_test,
	s_int32 *icap_stat)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *op = serv_test->test_op;
	struct test_wlan_info *winfos = serv_test->test_winfo;

	if (op->op_get_icap_status)
		ret = op->op_get_icap_status(winfos, icap_stat);
	else
		ret = SERV_STATUS_SERV_TEST_NOT_SUPPORTED;

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_icap_max_data_len(
	struct service_test *serv_test,
	u_long *max_data_len)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *op = serv_test->test_op;
	struct test_wlan_info *winfos = serv_test->test_winfo;

	if (op->op_get_icap_max_data_len)
		ret = op->op_get_icap_max_data_len(winfos, max_data_len);
	else
		ret = SERV_STATUS_SERV_TEST_NOT_SUPPORTED;

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_icap_data(
	struct service_test *serv_test,
	s_int32 *icap_cnt,
	s_int32 *icap_data,
	u_int32 wf_num,
	u_int32 iq_type)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *op = serv_test->test_op;
	struct test_wlan_info *winfos = serv_test->test_winfo;

	if (op->op_get_icap_data)
		ret = op->op_get_icap_data(winfos, icap_cnt
					, icap_data, wf_num, iq_type);
	else
		ret = SERV_STATUS_SERV_TEST_NOT_SUPPORTED;

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_recal_cnt(
	struct service_test *serv_test,
	u_int32 *recal_cnt,
	u_int32 *recal_dw_num)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;

	ret = ops->op_get_recal_cnt(
			serv_test->test_winfo,
			recal_cnt,
			recal_dw_num);

	return ret;
}

s_int32 mt_serv_get_recal_content(
	struct service_test *serv_test,
	u_int32 *content)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;

	ret = ops->op_get_recal_content(
			serv_test->test_winfo,
			content);

	return ret;
}

s_int32 mt_serv_get_rxv_cnt(
	struct service_test *serv_test,
	u_int32 *rxv_cnt,
	u_int32 *rxv_dw_num)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_get_rxv_cnt(
		serv_test->test_winfo,
		rxv_cnt,
		rxv_dw_num);

	return ret;
}

s_int32 mt_serv_get_rxv_content(
	struct service_test *serv_test,
	u_int32 dw_cnt,
	u_int32 *content)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_get_rxv_content(
		serv_test->test_winfo,
		dw_cnt,
		content);

	return ret;
}

s_int32 mt_serv_get_rdd_cnt(
	struct service_test *serv_test,
	u_int32 *rdd_cnt,
	u_int32 *rdd_dw_num)
{
	struct test_operation *ops;
	s_int32 ret = SERV_STATUS_SUCCESS;

	ops = serv_test->test_op;
	ret = ops->op_get_rdd_cnt(
		serv_test->test_winfo,
		rdd_cnt,
		rdd_dw_num);

	return ret;
}

s_int32 mt_serv_get_rdd_content(
	struct service_test *serv_test,
	u_int32 *content,
	u_int32 *total_cnt)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_get_rdd_content(
		serv_test->test_winfo,
		content, total_cnt);

	return ret;
}

s_int32 mt_serv_reset_txrx_counter(
	struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_wlan_info *winfos;
	struct test_configuration *config_band0;
	struct test_configuration *config_band1;
	struct test_rx_stat *test_rx_st;
	u_int8 ant_idx = 0, band_idx = 0;

	winfos = serv_test->test_winfo;
	config_band0 = &serv_test->test_config[TEST_DBDC_BAND0];
	config_band1 = &serv_test->test_config[TEST_DBDC_BAND1];

	for (band_idx = TEST_DBDC_BAND0;
		band_idx < TEST_DBDC_BAND_NUM; band_idx++) {
		test_rx_st = serv_test->test_rx_statistic + band_idx;
		sys_ad_zero_mem(test_rx_st,
				sizeof(struct test_rx_stat));

		for (ant_idx = 0; ant_idx < TEST_ANT_NUM; ant_idx++) {
			test_rx_st->rx_st_path[ant_idx].rssi = 0xFF;
			test_rx_st->rx_st_path[ant_idx].rcpi = 0xFF;
			test_rx_st->rx_st_path[ant_idx].fagc_ib_rssi = 0xFF;
			test_rx_st->rx_st_path[ant_idx].fagc_wb_rssi = 0xFF;
		}
	}

	config_band0->tx_stat.tx_done_cnt = 0;
	if (IS_TEST_DBDC(winfos))
		config_band1->tx_stat.tx_done_cnt = 0;

	ret = serv_test->test_op->op_reset_txrx_counter(
			serv_test->test_winfo);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_rx_vector_idx(
	struct service_test *serv_test, u_int32 group1, u_int32 group2)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_rx_vector_idx(
		serv_test->test_winfo,
		serv_test->ctrl_band_idx,
		group1,
		group2);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_fagc_rssi_path(
	struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_fagc_rssi_path(
		serv_test->test_winfo,
		serv_test->ctrl_band_idx,
		serv_test->test_config[TEST_DBDC_BAND0].fagc_path);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_rx_stat(
	struct service_test *serv_test,
	u_int8 band_idx,
	u_int8 blk_idx,
	u_int8 test_rx_stat_cat,
	struct test_rx_stat_u *st,
	u_int32 precise_rssi)
{
	s_int32 ret = SERV_STATUS_SERV_TEST_FAIL;
	struct test_operation *ops;
	struct test_wlan_info *winfos;
	struct test_rx_stat *stat;
	boolean dbdc_mode = FALSE;

	ops = serv_test->test_op;
	winfos = serv_test->test_winfo;
	stat = &serv_test->test_rx_statistic[band_idx];

	/* check dbdc mode condition */
	dbdc_mode = IS_TEST_DBDC(serv_test->test_winfo);

	switch (test_rx_stat_cat) {
	case TEST_RX_STAT_BAND:
		if (blk_idx >= TEST_DBDC_BAND_NUM)
			break;

		ret = ops->op_get_rx_stat_band(
		serv_test->test_winfo,
		band_idx,
		blk_idx,
		stat->rx_st_band + blk_idx,
		precise_rssi);

		sys_ad_move_mem(st, stat->rx_st_band + blk_idx,
				sizeof(struct test_rx_stat_band_info));
		break;
	case TEST_RX_STAT_PATH:
		if (blk_idx >= TEST_ANT_NUM)
			break;
#if (CFG_SUPPORT_CONNAC3X == 0) && (CFG_SUPPORT_CONNAC5X == 0)
		if ((dbdc_mode == 1) && (band_idx == 1))
			blk_idx = ANT_WF1;
#endif
		ret = ops->op_get_rx_stat_path(
		serv_test->test_winfo,
		band_idx,
		blk_idx,
		stat->rx_st_path + blk_idx);

		sys_ad_move_mem(st, stat->rx_st_path + blk_idx,
				sizeof(struct test_rx_stat_path_info));
		break;
	case TEST_RX_STAT_USER:
		if (blk_idx >= TEST_USER_NUM)
			break;

		ret = ops->op_get_rx_stat_user(
		serv_test->test_winfo,
		band_idx,
		blk_idx,
		stat->rx_st_user + blk_idx);

		sys_ad_move_mem(st, stat->rx_st_user + blk_idx,
				sizeof(struct test_rx_stat_user_info));
		break;
	case TEST_RX_STAT_COMM:
		ret = ops->op_get_rx_stat_comm(
		serv_test->test_winfo,
		band_idx,
		blk_idx,
		&stat->rx_st_comm);

		sys_ad_move_mem(st, &stat->rx_st_comm,
				sizeof(struct test_rx_stat_comm_info));
		break;
	default:
		break;
	}

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_capability(
	struct service_test *serv_test,
	struct test_capability *capability)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *op = serv_test->test_op;
	struct test_wlan_info *winfo = serv_test->test_winfo;

	ret = op->op_get_capability(winfo, capability);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_calibration_test_mode(
	struct service_test *serv_test, u_char mode)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *op = serv_test->test_op;
	struct test_wlan_info *winfo = serv_test->test_winfo;

	ret = op->op_calibration_test_mode(winfo, mode);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_do_cal_item(
	struct service_test *serv_test, u_int32 item)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;

	ret = serv_test->test_op->op_do_cal_item(
		serv_test->test_winfo,
		item, ctrl_band_idx);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_band_mode(
	struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_band_mode(
		serv_test->test_winfo,
		&serv_test->test_bstat);

	return ret;
}

s_int32 mt_serv_get_band_mode(
	struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	u_int32 band_type = TEST_BAND_TYPE_UNUSE;
	struct test_capability capability;
	u_int32 band_mode = BSTATE_GET_PARAM(serv_test, band_mode);

#if (CFG_SUPPORT_CONNAC2X == 1)
	/* set FW to sync status */
	mt_op_set_band_mode(
		serv_test->test_winfo,
		&serv_test->test_bstat);
#endif

	/* get content */
	ret = mt_serv_get_capability(serv_test, &capability);

	if (ret == SERV_STATUS_SUCCESS) {
		switch (ctrl_band_idx) {
		case TEST_DBDC_BAND0:
			band_type =
				(capability.ph_cap.channel_band_dbdc & 0xFF);

			/* check if single band */
			if ((band_mode == TEST_BAND_MODE_SINGLE_BAND0) ||
				(band_mode == TEST_BAND_MODE_SINGLE))
				band_type |=
				((capability.ph_cap.channel_band_dbdc >> 16) &
				0xFF);
			else if (band_mode == TEST_BAND_MODE_SINGLE_BAND1)
				band_type = TEST_BAND_TYPE_UNUSE;
			break;

		case TEST_DBDC_BAND1:
			band_type =
			((capability.ph_cap.channel_band_dbdc >> 16) &
			0xFF);

			/* check if single band */
			if ((band_mode == TEST_BAND_MODE_SINGLE_BAND0) ||
				(band_mode == TEST_BAND_MODE_SINGLE))
				band_type = TEST_BAND_TYPE_UNUSE;
			else if (band_mode == TEST_BAND_MODE_SINGLE_BAND1)
				band_type |=
				(capability.ph_cap.channel_band_dbdc & 0xFF);
			break;

		case TEST_DBDC_BAND2:
			band_type =
			(capability.ph_cap.channel_band_dbdc_ext & 0xFF);
			break;

		case TEST_DBDC_BAND3:
			band_type =
			((capability.ph_cap.channel_band_dbdc_ext >> 16) &
			0xFF);
			break;

		default:
			band_type = TEST_BAND_TYPE_UNUSE;
			break;
		}
	}

	SERV_LOG(SERV_DBG_CAT_TEST, SERV_DBG_LVL_ERROR,
		("%s: band_idx=%d, band_type=%u\n",
			__func__,
			ctrl_band_idx,
			band_type));

	BSTATE_SET_PARAM(serv_test, band_type, band_type);
	return ret;
}

s_int32 mt_serv_log_on_off(
	struct service_test *serv_test, u_int32 log_type,
	u_int32 log_ctrl, u_int32 log_size)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_log_on_off(
		serv_test->test_winfo,
		serv_test->ctrl_band_idx,
		log_type,
		log_ctrl,
		log_size);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_cfg_on_off(
	struct service_test *serv_test,
	u_int32 type,
	u_int32 enable,
	u_int32 band_idx,
	u_int32 ch_band)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_cfg_on_off(
			serv_test->test_winfo,
			type,
			enable,
			band_idx,
			ch_band);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_rx_filter_pkt_len(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_configuration *configs;
	struct test_operation *ops;

	configs = &serv_test->test_config[serv_test->ctrl_band_idx];
	ops = serv_test->test_op;
	ret = ops->op_set_rx_filter_pkt_len(
		serv_test->test_winfo,
		configs->rx_filter_en,
		serv_test->ctrl_band_idx,
		configs->rx_filter_pkt_len);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_antswap_capability(
	struct service_test *serv_test, u_int32 *antswap_support)
{
	s_int32 ret = SERV_STATUS_SUCCESS;

	struct test_operation *ops;

	ops = serv_test->test_op;

	ret = ops->op_get_antswap_capability(
			serv_test->test_winfo,
#if (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1)
			serv_test->ctrl_band_idx,
#endif /* (CFG_SUPPORT_CONNAC3X == 1) || (CFG_SUPPORT_CONNAC5X == 1) */
			antswap_support);

	return ret;
}

s_int32 mt_serv_set_antswap(
	struct service_test *serv_test, u_int32 ant)
{
	s_int32 ret = SERV_STATUS_SUCCESS;

	struct test_operation *ops;

	ops = serv_test->test_op;

	ret = ops->op_set_antswap(
			serv_test->test_winfo,
			ant);

	return ret;
}

s_int32 mt_serv_reg_eprm_operation(
	struct service_test *serv_test, u_int32 item)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops = serv_test->test_op;

	switch (item) {
	case SERV_TEST_REG_MAC_READ:
		ret = ops->op_read_bulk_mac_bbp_reg(
					serv_test->test_winfo,
					&serv_test->test_reg);
		break;

	case SERV_TEST_REG_MAC_WRITE:
		ret = ops->op_write_mac_bbp_reg(
					serv_test->test_winfo,
					&serv_test->test_reg);
		break;

	case SERV_TEST_REG_MAC_READ_BULK:
		ret = ops->op_read_bulk_mac_bbp_reg(
					serv_test->test_winfo,
					&serv_test->test_reg);
		break;

	case SERV_TEST_REG_RF_READ_BULK:
		ret = ops->op_read_bulk_rf_reg(
					serv_test->test_winfo,
					&serv_test->test_reg);
		break;

	case SERV_TEST_REG_RF_WRITE_BULK:
		ret = ops->op_write_bulk_rf_reg(
					serv_test->test_winfo,
					&serv_test->test_reg);
		break;

	case SERV_TEST_REG_CA53_READ:
		break;

	case SERV_TEST_REG_CA53_WRITE:
		break;

	case SERV_TEST_EEPROM_READ:
		ret = ops->op_read_bulk_eeprom(
					serv_test->test_winfo,
					&serv_test->test_eprm);
		break;

	case SERV_TEST_EEPROM_WRITE:
		ret = ops->op_write_bulk_eeprom(
					serv_test->test_winfo,
					&serv_test->test_eprm);
		break;

	case SERV_TEST_EEPROM_READ_BULK:
		ret = ops->op_read_bulk_eeprom(
					serv_test->test_winfo,
					&serv_test->test_eprm);
		break;

	case SERV_TEST_EEPROM_WRITE_BULK:
		ret = ops->op_write_bulk_eeprom(
					serv_test->test_winfo,
					&serv_test->test_eprm);
		break;

	case SERV_TEST_EEPROM_GET_FREE_EFUSE_BLOCK:
		ret = ops->op_get_free_efuse_block(
					serv_test->test_winfo,
					&serv_test->test_eprm);
		break;

	case SERV_TEST_EEPROM_WRITE_WRITE_BUFFER_DONE:
		break;

	default:
		return SERV_STATUS_SERV_TEST_INVALID_PARAM;
	}

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_mps_operation(
	struct service_test *serv_test,
	u_int32 item)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;

	/* Handle MPS operations */
	switch (item) {
	case SERV_TEST_MPS_START_TX:
		ret = serv_test->test_op->op_mps_start(
			serv_test->test_winfo,
			ctrl_band_idx);
		break;

	case SERV_TEST_MPS_STOP_TX:
		ret = serv_test->test_op->op_stop_tx(
			serv_test->test_winfo,
			ctrl_band_idx);
		break;

	default:
		ret = SERV_STATUS_SERV_TEST_INVALID_PARAM;
		break;
	}

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_mps_set_nss(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *test_config;
	struct test_mps_cb *mps_cb;

	test_config = &serv_test->test_config[ctrl_band_idx];
	mps_cb = &test_config->mps_cb;

	ret = serv_test->test_op->op_mps_set_nss(
			serv_test->test_winfo,
			mps_cb->mps_cnt,
			mps_cb->mps_setting);

	log_serv_error(__func__, ret);
	return ret;
}


s_int32 mt_serv_mps_set_per_packet_bw(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *test_config;
	struct test_mps_cb *mps_cb;

	test_config = &serv_test->test_config[ctrl_band_idx];
	mps_cb = &test_config->mps_cb;

	ret = serv_test->test_op->op_mps_set_per_packet_bw(
			serv_test->test_winfo,
			mps_cb->mps_cnt,
			mps_cb->mps_setting);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_mps_set_packet_count(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *test_config;
	struct test_mps_cb *mps_cb;

	test_config = &serv_test->test_config[ctrl_band_idx];
	mps_cb = &test_config->mps_cb;

	ret = serv_test->test_op->op_mps_set_packet_count(
			serv_test->test_winfo,
			mps_cb->mps_cnt,
			mps_cb->mps_setting);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_mps_set_payload_length(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *test_config;
	struct test_mps_cb *mps_cb;

	test_config = &serv_test->test_config[ctrl_band_idx];
	mps_cb = &test_config->mps_cb;

	ret = serv_test->test_op->op_mps_set_payload_length(
			serv_test->test_winfo,
			mps_cb->mps_cnt,
			mps_cb->mps_setting);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_mps_set_power_gain(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *test_config;
	struct test_mps_cb *mps_cb;

	test_config = &serv_test->test_config[ctrl_band_idx];
	mps_cb = &test_config->mps_cb;

	ret = serv_test->test_op->op_mps_set_power_gain(
			serv_test->test_winfo,
			mps_cb->mps_cnt,
			mps_cb->mps_setting);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_mps_set_seq_data(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *test_config;
	struct test_mps_cb *mps_cb;

	test_config = &serv_test->test_config[ctrl_band_idx];
	mps_cb = &test_config->mps_cb;

	ret = serv_test->test_op->op_mps_set_seq_data(
		serv_test->test_winfo,
		mps_cb->mps_cnt,
		mps_cb->mps_setting);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_tmr(struct service_test *serv_test)
{
	/* Execute operation */
	s_int32 ret = serv_test->test_op->op_set_tmr(
		serv_test->test_winfo,
		&serv_test->test_tmr);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_preamble(struct service_test *serv_test)
{
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	u_char tx_mode = serv_test->test_config[ctrl_band_idx].tx_mode;

	/* Execute operation */
	s_int32 ret = serv_test->test_op->op_set_preamble(
		serv_test->test_winfo,
		tx_mode);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_rate(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	u_char mcs = serv_test->test_config[ctrl_band_idx].mcs;

	/* Set the rate using test operation handler */
	ret = serv_test->test_op->op_set_rate(serv_test->test_winfo, mcs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_system_bw(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	u_char sys_bw = serv_test->test_config[ctrl_band_idx].bw;

	ret = serv_test->test_op->op_set_system_bw(
		serv_test->test_winfo,
		sys_bw);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_per_pkt_bw(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	u_char per_pkt_bw = serv_test->test_config[ctrl_band_idx].per_pkt_bw;

	ret = serv_test->test_op->op_set_per_pkt_bw(
		serv_test->test_winfo,
		per_pkt_bw);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_dbdc_tx_tone(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;

	configs = &serv_test->test_config[ctrl_band_idx];

	ret = serv_test->test_op->op_dbdc_tx_tone(
			serv_test->test_winfo,
			ctrl_band_idx,
			configs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_dbdc_continuous_tx(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_configuration *configs;

	configs = &serv_test->test_config[ctrl_band_idx];

	ret = serv_test->test_op->op_dbdc_continuous_tx(
			serv_test->test_winfo,
			ctrl_band_idx,
			configs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_tx_info(struct service_test *serv_test)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_configuration *test_configs_band0;
	struct test_configuration *test_configs_band1;
	struct test_configuration *test_configs_band2;

	test_configs_band0 = &serv_test->test_config[TEST_DBDC_BAND0];
	test_configs_band1 = &serv_test->test_config[TEST_DBDC_BAND1];
	test_configs_band2 = &serv_test->test_config[TEST_DBDC_BAND2];

	ret = serv_test->test_op->op_get_tx_info(
		serv_test->test_winfo,
		test_configs_band0,
		test_configs_band1,
		test_configs_band2);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_wf_path_comb(
	struct service_test *serv_test,
	u_int8 band_idx,
	boolean dbdc_mode_en,
	u_int8 *path,
	u_int8 *path_len
)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_configuration *test_configs;

	test_configs = &serv_test->test_config[TEST_DBDC_BAND0];

	ret = serv_test->test_op->op_get_wf_path_comb(
			serv_test->test_winfo,
			band_idx,
			dbdc_mode_en,
			path,
			path_len);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_listmode_cmd(struct service_test *serv_test,
	u_int8 *para, u_int16 para_len, u_int32 *rsp_len, void *rsp_data)
{
	s_int32 ret = SERV_STATUS_SUCCESS;

	ret = serv_test->test_op->op_listmode_cmd(
		serv_test->test_winfo, para, para_len, rsp_len, rsp_data);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_efem_mode(
	struct service_test *serv_test,
	u_int32 band_idx,
	u_int32 ch_band,
	u_int32 wf_path,
	u_int32 enable,
	u_int32 mode,
	u_int32 level)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_efem_mode(
		serv_test->test_winfo,
		band_idx,
		ch_band,
		wf_path,
		enable,
		mode,
		level);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_tx_gain(
	struct service_test *serv_test,
	u_int32 band_idx,
	u_int32 ch_band,
	u_int32 wf_path,
	u_int32 enable,
	u_int32 gain_type,
	u_int32 value)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_tx_gain(
		serv_test->test_winfo,
		band_idx,
		ch_band,
		wf_path,
		enable,
		gain_type,
		value);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_etssi_gain(
	struct service_test *serv_test,
	u_int32 band_idx,
	u_int32 ch_band,
	u_int32 wf_path,
	u_int32 enable,
	u_int32 gain_value)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_etssi_gain(
		serv_test->test_winfo,
		band_idx,
		ch_band,
		wf_path,
		enable,
		gain_value);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_tssi_meas_dbv(
	struct service_test *serv_test,
	u_int32 band_idx,
	u_int32 wf_path,
	u_int32 *dbv_value)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_get_tssi_meas_dbv(
		serv_test->test_winfo,
		band_idx,
		wf_path,
		dbv_value);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_ant_pwr_offset(
	struct service_test *serv_test,
	u_int32 band_idx,
	u_int32 ant_idx,
	u_int32 power_offset)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_set_ant_pwr_offset(
		serv_test->test_winfo,
		band_idx,
		ant_idx,
		power_offset);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_get_sleep_check(
	struct service_test *serv_test,
	u_int32 action,
	u_int32 *sleep_result)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_get_sleep_check(
		serv_test->test_winfo,
		action,
		sleep_result);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_at_cmd_get(
	struct service_test *serv_test,
	u_int32 key,
	u_int32 sub_key,
	u_int32 *result)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_at_cmd_get(
		serv_test->test_winfo,
		key,
		sub_key,
		result);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_set_channel_switch_mode(
	struct service_test *serv_test,
	u_int32 band_idx)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	//u_char ctrl_band_idx = serv_test->ctrl_band_idx;
	struct test_operation *ops;
	struct test_configuration *configs;

	configs = serv_test->test_config;
	ops = serv_test->test_op;

	ret = ops->op_set_channel_switch_mode(
		serv_test->test_winfo,
		band_idx,
		configs);

	log_serv_error(__func__, ret);
	return ret;
}

s_int32 mt_serv_at_cmd_set(
	struct service_test *serv_test,
	u_int32 key,
	u_int32 value)
{
	s_int32 ret = SERV_STATUS_SUCCESS;
	struct test_operation *ops;

	ops = serv_test->test_op;
	ret = ops->op_at_cmd_set(
		serv_test->test_winfo,
		key,
		value);

	log_serv_error(__func__, ret);
	return ret;
}
