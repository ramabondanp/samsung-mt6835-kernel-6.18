/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 - 2024 MediaTek Inc.
 */

#ifndef _GPS_MCU_HIF_API_H
#define _GPS_MCU_HIF_API_H

/* linux kernel no need to include this, but some os may need */
/* #include <stdbool.h> */
#include "gps_mcu_hif_shared_struct.h"

#if 1 /* Impl them on target and host correspondingly */
extern union gps_mcu_hif_ap2mcu_shared_data_union *p_gps_mcu_hif_ap2mcu_region;
extern union gps_mcu_hif_mcu2ap_shared_data_union *p_gps_mcu_hif_mcu2ap_region;

void gps_mcu_hif_init(void);

/* protect critical section such as bitmask uint which may set/clear by tasks */
void gps_mcu_hif_lock(void);
void gps_mcu_hif_unlock(void);

/* return true for okay */
enum gps_mcu_hif_send_status {
	GPS_MCU_HIF_SEND_OK,
	GPS_MCU_HIF_SEND_FAIL_DUE_TO_NOT_FINSIHED,
	GPS_MCU_HIF_SEND_FAIL_DUE_TO_FW_OWN_FAIL,
	GPS_MCU_HIF_SEND_FAIL_DUE_TO_CCIF_BUSY,
	GPS_MCU_HIF_SEND_STATUS_NUM
};

bool gps_mcu_hif_send(enum gps_mcu_hif_ch hif_ch,
	const unsigned char *p_data, unsigned int data_len);

bool gps_mcu_hif_send_v2(enum gps_mcu_hif_ch hif_ch,
	const unsigned char *p_data, unsigned int data_len,
	enum gps_mcu_hif_send_status *if_send_ok);

typedef bool (*gps_mcu_hif_ch_on_recv_cb)(const unsigned char *p_data, unsigned int data_len);

/* data are between rd_idx and wr_idx*/
bool gps_mcu_hif_on_recv(enum gps_mcu_hif_ch hif_ch,
	const unsigned char *p_data, unsigned int data_len);
bool gps_mcu_hif_on_recv_ring(enum gps_mcu_hif_ch hif_ch,
	const unsigned char *p_buf, unsigned buf_len,
	unsigned int rd_idx, unsigned int wr_idx);
#endif

#if 1 /* Impl them in common or core and reuse them for both sides */
const struct gps_mcu_hif_ap2mcu_shared_data *gps_mcu_hif_get_ap2mcu_shared_data_ptr(void);
const struct gps_mcu_hif_mcu2ap_shared_data *gps_mcu_hif_get_mcu2ap_shared_data_ptr(void);
struct gps_mcu_hif_ap2mcu_shared_data *gps_mcu_hif_get_ap2mcu_shared_data_mut_ptr(void);
struct gps_mcu_hif_mcu2ap_shared_data *gps_mcu_hif_get_mcu2ap_shared_data_mut_ptr(void);

unsigned int gps_mcu_hif_get_ap2mcu_buf_start(void);
unsigned int gps_mcu_hif_get_ap2mcu_buf_end(void);

unsigned int gps_mcu_hif_get_mcu2ap_buf_start(void);
unsigned int gps_mcu_hif_get_mcu2ap_buf_end(void);

enum gps_mcu_hif_trans gps_mcu_hif_get_ap2mcu_trans(enum gps_mcu_hif_ch hif_ch);
enum gps_mcu_hif_trans gps_mcu_hif_get_mcu2ap_trans(enum gps_mcu_hif_ch hif_ch);
enum gps_mcu_hif_ch gps_mcu_hif_get_trans_hif_ch(enum gps_mcu_hif_trans trans_id);
enum gps_mcu_hif_ch gps_mcu_hif_get_trans_hif_ch_dir(enum gps_mcu_hif_trans trans_id, bool *p_is_ap2mcu);

bool gps_mcu_hif_is_trans_req_sent(enum gps_mcu_hif_trans trans_id);
bool gps_mcu_hif_is_trans_req_received(enum gps_mcu_hif_trans trans_id);
bool gps_mcu_hif_is_trans_req_finished(enum gps_mcu_hif_trans trans_id);

void gps_mcu_hif_host_set_trans_req_sent(enum gps_mcu_hif_trans trans_id);
void gps_mcu_hif_host_clr_trans_req_sent(enum gps_mcu_hif_trans trans_id);

void gps_mcu_hif_target_set_trans_req_received(enum gps_mcu_hif_trans trans_id);
void gps_mcu_hif_target_clr_trans_req_received(enum gps_mcu_hif_trans trans_id);
void gps_mcu_hif_target_set_trans_req_finished(enum gps_mcu_hif_trans trans_id);
void gps_mcu_hif_target_clr_trans_req_finished(enum gps_mcu_hif_trans trans_id);
#endif

#if 1 /* Target on api */
void gps_mcu_hif_target_on_trans_done(enum gps_mcu_hif_trans trans_id);
void gps_mcu_hif_target_may_retry_ap2mcu_recv(enum gps_mcu_hif_ch hif_ch);
void gps_mcu_hif_target_notify_host_trans_done(enum gps_mcu_hif_trans trans_id);
void gps_mcu_hif_target_on_host_trigger_tx(enum gps_mcu_hif_ch ch);
void gps_mcu_hif_target_on_host_trigger_rx(enum gps_mcu_hif_ch ch);
void gps_mcu_hif_target_on_host_trigger_rx2(enum gps_mcu_hif_ch hif_ch);
void gps_mcu_hif_target_on_intf_task_parsed(enum gps_mcu_hif_ch hif_ch);
void gps_mcu_hif_target_ccif_irq_handler_in_task(bool clear_has_msg);
void gps_mcu_hif_target_ccif_isr(void);

enum isr_records_point {
	GPS_MCU_HIF_CCIF_ISR_PENDING,
	GPS_MCU_HIF_CCIF_ISR_NO_PENDING,

	GPS_MCU_HIF_CCIF_ISR_STATE_NUM
};

struct gps_mcu_hif_target_ccif_records_isr {
	unsigned int tick0;
	unsigned int cnt;
};

struct gps_mcu_hif_target_ccif_records {
	struct gps_mcu_hif_target_ccif_records_isr isr_record[GPS_MCU_HIF_CCIF_ISR_STATE_NUM];
	struct gps_mcu_hif_trans_start_desc start_desc[GPS_MCU_HIF_TRANS_NUM];
	unsigned int record_start_desc_tick[GPS_MCU_HIF_TRANS_NUM];
};
void gps_mcu_ccif_record_init(void);
#endif

/* Direct shared data api */
enum gps_mcu_hif_ds_validate_res {
	GPS_MCU_DS_VALID_OK,
	GPS_MCU_DS_VALID_ERR_NOT_SUPPORT,
	GPS_MCU_DS_VALID_ERR_OFFSET,
	GPS_MCU_DS_VALID_ERR_PAT0,
	GPS_MCU_DS_VALID_ERR_LEN,
	GPS_MCU_DS_VALID_ERR_VER,
	GPS_MCU_DS_VALID_ERR_PAT1,
};

enum gps_mcu_hif_ds_validate_res gps_mcu_hif_ds_validate_ap2mcu_region2(void);
enum gps_mcu_hif_ds_validate_res gps_mcu_hif_ds_validate_mcu2ap_region2(void);
bool gps_mcu_hif_ds_validate_ap2mcu_region(void);
bool gps_mcu_hif_ds_validate_mcu2ap_region(void);
bool gps_mcu_hif_ds_get_ap2mcu_pcie_sleep_status(void);
bool gps_mcu_hif_ds_get_ap2mcu_ap_sleep_status(void);
unsigned int gps_mcu_hif_ds_get_ap2mcu_ap_dvfs_status_bitmask(void);
bool gps_mcu_hif_ds_get_mcu2ap_cldma4_op_ongoing_status(void);
bool gps_mcu_hif_ds_get_mcu2ap_cldma4_op_pending_status(void);

void gps_mcu_hif_ds_host_init_ap2mcu_region(void);
void gps_mcu_hif_ds_host_set_ap2mcu_pcie_sleep_status(bool sleep);
void gps_mcu_hif_ds_host_set_ap2mcu_ap_sleep_status(bool sleep);
void gps_mcu_hif_ds_host_set_ap2mcu_ap_dvfs_status_bitmask(unsigned int bitmask);

void gps_mcu_hif_ds_target_init_mcu2ap_region(void);
void gps_mcu_hif_ds_target_set_mcu2ap_cldma4_op_ongoing_status(bool ongoing);
void gps_mcu_hif_ds_target_set_mcu2ap_cldma4_op_pending_status(bool pending);

/* Implement on each side separately */
void gps_mcu_hif_ds_show_ap2mcu_region(void);
void gps_mcu_hif_ds_show_mcu2ap_region(void);

#endif /* _GPS_MCU_HIF_API_H */

