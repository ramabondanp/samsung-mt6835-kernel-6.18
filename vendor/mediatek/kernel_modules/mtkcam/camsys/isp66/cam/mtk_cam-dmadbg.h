/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#ifndef __MTK_CAM_RAW_DMADBG_H
#define __MTK_CAM_RAW_DMADBG_H

#include "mtk_cam-raw_debug.h"

/* ISP66 */
/* CAM_CQDMA_TOP */
static __maybe_unused struct dma_debug_item dbg_CQI_R1[] = {
	{0x2000000, "cqi_r1 32(hex) 0000"},
	{0x2000100, "cqi_r1 state_checksum"},
	{0x2000200, "cqi_r1 line_pix_cnt_tmp"},
	{0x2000300, "cqi_r1 line_pix_cnt"},
	{0x2000500, "cqi_r1 smi_debug_data (case 0)"},
	{0x2010600, "cqi_r1 aff(fifo)_debug_data (case 1)"},
	{0x2030600, "cqi_r1 aff(fifo)_debug_data (case 3)"},
	{0x2000a00, "cqi_r1 ufo_state_checksum"},
	{0x2000b00, "cqi_r1 ufo_line_pix_cnt_tmp"},
	{0x2000c00, "cqi_r1 ufo_line_pix_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_CQI_R2[] = {
	{0x2000001, "cqi_r2 32(hex) 0000"},
	{0x2000101, "cqi_r2 state_checksum"},
	{0x2000201, "cqi_r2 line_pix_cnt_tmp"},
	{0x2000301, "cqi_r2 line_pix_cnt"},
	{0x2000501, "cqi_r2 smi_debug_data (case 0)"},
	{0x2010601, "cqi_r2 aff(fifo)_debug_data (case 1)"},
	{0x2030601, "cqi_r2 aff(fifo)_debug_data (case 3)"},
	{0x2000a01, "cqi_r2 ufo_state_checksum"},
	{0x2000b01, "cqi_r2 ufo_line_pix_cnt_tmp"},
	{0x2000c01, "cqi_r2 ufo_line_pix_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_CQI_R3[] = {
	{0x2000002, "cqi_r3 32(hex) 0000"},
	{0x2000102, "cqi_r3 state_checksum"},
	{0x2000202, "cqi_r3 line_pix_cnt_tmp"},
	{0x2000302, "cqi_r3 line_pix_cnt"},
	{0x2000502, "cqi_r3 smi_debug_data (case 0)"},
	{0x2010602, "cqi_r3 aff(fifo)_debug_data (case 1)"},
	{0x2030602, "cqi_r3 aff(fifo)_debug_data (case 3)"},
	{0x2000a02, "cqi_r3 ufo_state_checksum"},
	{0x2000b02, "cqi_r3 ufo_line_pix_cnt_tmp"},
	{0x2000c02, "cqi_r3 ufo_line_pix_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_CQI_R4[] = {
	{0x2000003, "cqi_r4 32(hex) 0000"},
	{0x2000103, "cqi_r4 state_checksum"},
	{0x2000203, "cqi_r4 line_pix_cnt_tmp"},
	{0x2000303, "cqi_r4 line_pix_cnt"},
	{0x2000503, "cqi_r4 smi_debug_data (case 0)"},
	{0x2010603, "cqi_r4 aff(fifo)_debug_data (case 1)"},
	{0x2030603, "cqi_r4 aff(fifo)_debug_data (case 3)"},
	{0x2000a03, "cqi_r4 ufo_state_checksum"},
	{0x2000b03, "cqi_r4 ufo_line_pix_cnt_tmp"},
	{0x2000c03, "cqi_r4 ufo_line_pix_cnt"},
};

/* CAMRAWDMATOP RDMA */
static __maybe_unused struct dma_debug_item dbg_RAWI_R2[] = {
	{0x20000000, "rawi_r2 32(hex) 0000"},
	{0x20000100, "rawi_r2 state_checksum"},
	{0x20000200, "rawi_r2 line_pix_cnt_tmp"},
	{0x20000300, "rawi_r2 line_pix_cnt"},
	{0x20000500, "rawi_r2 smi_debug_data (case 0)"},
	{0x20010600, "rawi_r2 aff(fifo)_debug_data (case 1)"},
	{0x20030600, "rawi_r2 aff(fifo)_debug_data (case 3)"},
	{0x20000a00, "rawi_r2 ufo_state_checksum"},
	{0x20000b00, "rawi_r2 ufo_line_pix_cnt_tmp"},
	{0x20000c00, "rawi_r2 ufo_line_pix_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_UFDI_R2[] = {
	{0x20000001, "ufdi_r2 32(hex) 0000"},
	{0x20000101, "ufdi_r2 state_checksum"},
	{0x20000201, "ufdi_r2 line_pix_cnt_tmp"},
	{0x20000301, "ufdi_r2 line_pix_cnt"},
	{0x20000501, "ufdi_r2 smi_debug_data (case 0)"},
	{0x20010601, "ufdi_r2 aff(fifo)_debug_data (case 1)"},
	{0x20030601, "ufdi_r2 aff(fifo)_debug_data (case 3)"},
	{0x20000a01, "ufdi_r2 ufo_state_checksum"},
	{0x20000b01, "ufdi_r2 ufo_line_pix_cnt_tmp"},
	{0x20000c01, "ufdi_r2 ufo_line_pix_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_RAWI_R5[] = {
	{0x20000004, "rawi_r5 32(hex) 0000"},
	{0x20000104, "rawi_r5 state_checksum"},
	{0x20000204, "rawi_r5 line_pix_cnt_tmp"},
	{0x20000304, "rawi_r5 line_pix_cnt"},
	{0x20000504, "rawi_r5 smi_debug_data (case 0)"},
	{0x20010604, "rawi_r5 aff(fifo)_debug_data (case 1)"},
	{0x20030604, "rawi_r5 aff(fifo)_debug_data (case 3)"},
	{0x20000a04, "rawi_r5 ufo_state_checksum"},
	{0x20000b04, "rawi_r5 ufo_line_pix_cnt_tmp"},
	{0x20000c04, "rawi_r5 ufo_line_pix_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_UFDI_R5[] = {
	{0x20000005, "ufdi_r5 32(hex) 0000"},
	{0x20000105, "ufdi_r5 state_checksum"},
	{0x20000205, "ufdi_r5 line_pix_cnt_tmp"},
	{0x20000305, "ufdi_r5 line_pix_cnt"},
	{0x20000505, "ufdi_r5 smi_debug_data (case 0)"},
	{0x20010605, "ufdi_r5 aff(fifo)_debug_data (case 1)"},
	{0x20030605, "ufdi_r5 aff(fifo)_debug_data (case 3)"},
	{0x20000a05, "ufdi_r5 ufo_state_checksum"},
	{0x20000b05, "ufdi_r5 ufo_line_pix_cnt_tmp"},
	{0x20000c05, "ufdi_r5 ufo_line_pix_cnt"},
};

/* BPCI_R1, BPCI_R2, BPCI_R3 */
/* FPRI_R1, PDI_R1, CACI_R1 */
/* LTMSCTI_R1 */
/* void, AEI_R1 */

static __maybe_unused struct dma_debug_item dbg_LSCI_R1[] = {
	{0x2000000a, "lsci_r1 32(hex) 0000"},
	{0x2000010a, "lsci_r1 state_checksum"},
	{0x2000020a, "lsci_r1 line_pix_cnt_tmp"},
	{0x2000030a, "lsci_r1 line_pix_cnt"},
	{0x2000040a, "lsci_r1 important_status"},
	{0x2000050a, "lsci_r1 cmd_data_cnt"},
	{0x2000060a, "lsci_r1 tilex_byte_cnt"},
	{0x2000070a, "lsci_r1 tiley_cnt"},
	{0x2000080a, "lsci_r1 burst_line_cnt"},
};


/* CAMRAWDMATOP WDMA */
static __maybe_unused struct dma_debug_item dbg_IMGO_R1[] = {
	{0x20000020, "imgo_r1 32(hex) 0000"},
	{0x20000120, "imgo_r1 state_checksum"},
	{0x20000220, "imgo_r1 line_pix_cnt_tmp"},
	{0x20000320, "imgo_r1 line_pix_cnt"},
	{0x20000820, "imgo_r1 smi_debug_data (case 0)"},
	{0x20010720, "imgo_r1 aff(fifo)_debug_data (case 1)"},
	{0x20030720, "imgo_r1 aff(fifo)_debug_data (case 3)"},

	{0x76800051, "imgo_r1_smi_port / plane-0 (i.e. imgo_r1) / data-crc"},
	{0x20001ffe, "imgo_r1_smi_port / plane-0 / maddr_max record"},
	{0x20001fff, "imgo_r1_smi_port / plane-0 / maddr_min record"},
};
/* UFEO_R1 */
/* DRZB2NO_R1, FLKO_R1 */
/* void, FHO_R1, void, STATCOLO_R1 */
/* DFLKO_R1, DFLKBO_R1 */
static __maybe_unused struct dma_debug_item dbg_PDO_R1[] = {
	{0x20000023, "pdo_r1 32(hex) 0000"},
	{0x20000123, "pdo_r1 state_checksum"},
	{0x20000223, "pdo_r1 line_pix_cnt_tmp"},
	{0x20000323, "pdo_r1 line_pix_cnt"},
	{0x20000823, "pdo_r1 smi_debug_data (case 0)"},
	{0x20010723, "pdo_r1 aff(fifo)_debug_data (case 1)"},
	{0x20030723, "pdo_r1 aff(fifo)_debug_data (case 3)"},
};


/* CAMYUVDMATOP WDMA */
static __maybe_unused struct dma_debug_item dbg_YUVO_R1[] = {
	{0x20000000, "yuvo_r1 32(hex) 0000"},
	{0x20000100, "yuvo_r1 state_checksum"},
	{0x20000200, "yuvo_r1 line_pix_cnt_tmp"},
	{0x20000300, "yuvo_r1 line_pix_cnt"},
	{0x20000800, "yuvo_r1 smi_debug_data (case 0)"},
	{0x20010700, "yuvo_r1 aff(fifo)_debug_data (case 1)"},
	{0x20030700, "yuvo_r1 aff(fifo)_debug_data (case 3)"},

	{0x20000001, "yuvbo_r1 32(hex) 0000"},
	{0x20000101, "yuvbo_r1 state_checksum"},
	{0x20000201, "yuvbo_r1 line_pix_cnt_tmp"},
	{0x20000301, "yuvbo_r1 line_pix_cnt"},
	{0x20000801, "yuvbo_r1 smi_debug_data (case 0)"},
	{0x20010701, "yuvbo_r1 aff(fifo)_debug_data (case 1)"},
	{0x20030701, "yuvbo_r1 aff(fifo)_debug_data (case 3)"},

	{0x20000002, "yuvco_r1 32(hex) 0000"},
	{0x20000102, "yuvco_r1 state_checksum"},
	{0x20000202, "yuvco_r1 line_pix_cnt_tmp"},
	{0x20000302, "yuvco_r1 line_pix_cnt"},
	{0x20000802, "yuvco_r1 smi_debug_data (case 0)"},
	{0x20010702, "yuvco_r1 aff(fifo)_debug_data (case 1)"},
	{0x20030702, "yuvco_r1 aff(fifo)_debug_data (case 3)"},

	{0x20000003, "yuvdo_r1 32(hex) 0000"},
	{0x20000103, "yuvdo_r1 state_checksum"},
	{0x20000203, "yuvdo_r1 line_pix_cnt_tmp"},
	{0x20000303, "yuvdo_r1 line_pix_cnt"},
	{0x20000803, "yuvdo_r1 smi_debug_data (case 0)"},
	{0x20010703, "yuvdo_r1 aff(fifo)_debug_data (case 1)"},
	{0x20030703, "yuvdo_r1 aff(fifo)_debug_data (case 3)"},
};
static __maybe_unused struct dma_debug_item dbg_YUVO_R3[] = {
	{0x20000004, "yuvo_r3 32(hex) 0000"},
	{0x20000104, "yuvo_r3 state_checksum"},
	{0x20000204, "yuvo_r3 line_pix_cnt_tmp"},
	{0x20000304, "yuvo_r3 line_pix_cnt"},
	{0x20000804, "yuvo_r3 smi_debug_data (case 0)"},
	{0x20010704, "yuvo_r3 aff(fifo)_debug_data (case 1)"},
	{0x20030704, "yuvo_r3 aff(fifo)_debug_data (case 3)"},

	{0x20000005, "yuvbo_r3 32(hex) 0000"},
	{0x20000105, "yuvbo_r3 state_checksum"},
	{0x20000205, "yuvbo_r3 line_pix_cnt_tmp"},
	{0x20000305, "yuvbo_r3 line_pix_cnt"},
	{0x20000805, "yuvbo_r3 smi_debug_data (case 0)"},
	{0x20010705, "yuvbo_r3 aff(fifo)_debug_data (case 1)"},
	{0x20030705, "yuvbo_r3 aff(fifo)_debug_data (case 3)"},

	{0x20000006, "yuvco_r3 32(hex) 0000"},
	{0x20000106, "yuvco_r3 state_checksum"},
	{0x20000206, "yuvco_r3 line_pix_cnt_tmp"},
	{0x20000306, "yuvco_r3 line_pix_cnt"},
	{0x20000806, "yuvco_r3 smi_debug_data (case 0)"},
	{0x20010706, "yuvco_r3 aff(fifo)_debug_data (case 1)"},
	{0x20030706, "yuvco_r3 aff(fifo)_debug_data (case 3)"},

	{0x20000007, "yuvdo_r3 32(hex) 0000"},
	{0x20000107, "yuvdo_r3 state_checksum"},
	{0x20000207, "yuvdo_r3 line_pix_cnt_tmp"},
	{0x20000307, "yuvdo_r3 line_pix_cnt"},
	{0x20000807, "yuvdo_r3 smi_debug_data (case 0)"},
	{0x20010707, "yuvdo_r3 aff(fifo)_debug_data (case 1)"},
	{0x20030707, "yuvdo_r3 aff(fifo)_debug_data (case 3)"},
};
static __maybe_unused struct dma_debug_item dbg_YUVO_R2[] = {
	{0x20000008, "yuvo_r2 32(hex) 0000"},
	{0x20000108, "yuvo_r2 state_checksum"},
	{0x20000208, "yuvo_r2 line_pix_cnt_tmp"},
	{0x20000308, "yuvo_r2 line_pix_cnt"},
	{0x20000408, "yuvo_r2 important_status"},
	{0x20000508, "yuvo_r2 cmd_data_cnt"},
	{0x20000608, "yuvo_r2 cmd_cnt_for_bvalid_phase"},
	{0x20000708, "yuvo_r2 input_h_cnt"},
	{0x20000808, "yuvo_r2 input_v_cnt"},
	{0x20000908, "yuvo_r2 xfer_y_cnt"},
	{0x20000a08, "yuvo_r2 pcrp_debug_data"},
	{0x20000b08, "yuvo_r2 ag_rdy, sram_fifo_full"},
	{0x20000c08, "yuvo_r2 data_pre_cnt"},

	{0x20000009, "yuvbo_r2 32(hex) 0000"},
	{0x20000109, "yuvbo_r2 state_checksum"},
	{0x20000209, "yuvbo_r2 line_pix_cnt_tmp"},
	{0x20000309, "yuvbo_r2 line_pix_cnt"},
	{0x20000409, "yuvbo_r2 important_status"},
	{0x20000509, "yuvbo_r2 cmd_data_cnt"},
	{0x20000609, "yuvbo_r2 cmd_cnt_for_bvalid_phase"},
	{0x20000709, "yuvbo_r2 input_h_cnt"},
	{0x20000809, "yuvbo_r2 input_v_cnt"},
	{0x20000909, "yuvbo_r2 xfer_y_cnt"},
	{0x20000a09, "yuvbo_r2 pcrp_debug_data"},
	{0x20000b09, "yuvbo_r2 ag_rdy, sram_fifo_full"},
	{0x20000c09, "yuvbo_r2 data_pre_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_YUVO_R4[] = {
	{0x2000000a, "yuvo_r4 32(hex) 0000"},
	{0x2000010a, "yuvo_r4 state_checksum"},
	{0x2000020a, "yuvo_r4 line_pix_cnt_tmp"},
	{0x2000030a, "yuvo_r4 line_pix_cnt"},
	{0x2000040a, "yuvo_r4 important_status"},
	{0x2000050a, "yuvo_r4 cmd_data_cnt"},
	{0x2000060a, "yuvo_r4 cmd_cnt_for_bvalid_phase"},
	{0x2000070a, "yuvo_r4 input_h_cnt"},
	{0x2000080a, "yuvo_r4 input_v_cnt"},
	{0x2000090a, "yuvo_r4 xfer_y_cnt"},
	{0x20000a0a, "yuvo_r4 pcrp_debug_data"},
	{0x20000b0a, "yuvo_r4 ag_rdy, sram_fifo_full"},
	{0x20000c0a, "yuvo_r4 data_pre_cnt"},

	{0x2000000b, "yuvbo_r4 32(hex) 0000"},
	{0x2000010b, "yuvbo_r4 state_checksum"},
	{0x2000020b, "yuvbo_r4 line_pix_cnt_tmp"},
	{0x2000030b, "yuvbo_r4 line_pix_cnt"},
	{0x2000040b, "yuvbo_r4 important_status"},
	{0x2000050b, "yuvbo_r4 cmd_data_cnt"},
	{0x2000060b, "yuvbo_r4 cmd_cnt_for_bvalid_phase"},
	{0x2000070b, "yuvbo_r4 input_h_cnt"},
	{0x2000080b, "yuvbo_r4 input_v_cnt"},
	{0x2000090b, "yuvbo_r4 xfer_y_cnt"},
	{0x20000a0b, "yuvbo_r4 pcrp_debug_data"},
	{0x20000b0b, "yuvbo_r4 ag_rdy, sram_fifo_full"},
	{0x20000c0b, "yuvbo_r4 data_pre_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_TCYSO_R1[] = {
	{0x2000000c, "tcyso_r1 32(hex) 0000"},
	{0x2000010c, "tcyso_r1 state_checksum"},
	{0x2000020c, "tcyso_r1 line_pix_cnt_tmp"},
	{0x2000030c, "tcyso_r1 line_pix_cnt"},
	{0x2000040c, "tcyso_r1 important_status"},
	{0x2000050c, "tcyso_r1 cmd_data_cnt"},
	{0x2000060c, "tcyso_r1 cmd_cnt_for_v=bvalid_phase"},
	{0x2000070c, "tcyso_r1 input_h_cnt"},
	{0x2000080c, "tcyso_r1 input_v_cnt"},
	{0x2000090c, "tcyso_r1 xfer_y_cnt"},
	{0x20000a0c, "tcyso_r1 pcrp_debug_data"},
	{0x20000b0c, "tcyso_r1 ag_rdy,sram_fifo_full"},
	{0x20000c0c, "tcyso_r1 data_pre_cnt"},
};
static __maybe_unused struct dma_debug_item dbg_RZH1N2TO_R2[] = {
	{0x2000001d, "rzh1n2to_r2 32(hex) 0000"},
	{0x2000011d, "rzh1n2to_r2 state_checksum"},
	{0x2000021d, "rzh1n2to_r2 line_pix_cnt_tmp"},
	{0x2000031d, "rzh1n2to_r2 line_pix_cnt"},
	{0x2000041d, "rzh1n2to_r2 important_status"},
	{0x2000051d, "rzh1n2to_r2 cmd_data_cnt"},
	{0x2000061d, "rzh1n2to_r2 cmd_cnt_for_v=bvalid_phase"},
	{0x2000071d, "rzh1n2to_r2 input_h_cnt"},
	{0x2000081d, "rzh1n2to_r2 input_v_cnt"},
	{0x2000091d, "rzh1n2to_r2 xfer_y_cnt"},
	{0x20000a1d, "rzh1n2to_r2 pcrp_debug_data"},
	{0x20000b1d, "rzh1n2to_r2 ag_rdy,sram_fifo_full"},
	{0x20000c1d, "rzh1n2to_r2 data_pre_cnt"},
};
/* DRZH2NO_R1, DRZH2NO_R8 */
/* TSFSO_R1 */
/* DRZH1NO_R1, DRZH1NBO_R1, AFO_R1 */
static __maybe_unused struct dma_debug_item dbg_DRZS4NO_R3[] = {
	{0x20000010, "drzs4no_r3 32(hex) 0000"},
	{0x20000110, "drzs4no_r3 state_checksum"},
	{0x20000210, "drzs4no_r3 line_pix_cnt_tmp"},
	{0x20000310, "drzs4no_r3 line_pix_cnt"},
	{0x20000410, "drzs4no_r3 important_status"},
	{0x20000510, "drzs4no_r3 cmd_data_cnt"},
	{0x20000610, "drzs4no_r3 cmd_cnt_for_v=bvalid_phase"},
	{0x20000710, "drzs4no_r3 input_h_cnt"},
	{0x20000810, "drzs4no_r3 input_v_cnt"},
	{0x20000910, "drzs4no_r3 xfer_y_cnt"},
	{0x20000a10, "drzs4no_r3 pcrp_debug_data"},
	{0x20000b10, "drzs4no_r3 ag_rdy,sram_fifo_full"},
	{0x20000c10, "drzs4no_r3 data_pre_cnt"},
};
/* GMPO_R1 */
/* AEO_R1, void, LTMSBO_R1, LTMSGO_R1 */
/* AWBO_R1, void, AEHO_R1, AEDO_R1 */

#endif /*__MTK_CAM_RAW_DMADBG_H*/
