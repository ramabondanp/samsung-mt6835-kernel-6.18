/* SPDX-License-Identifier: BSD-2-Clause */
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include "wlan_hw_dbg.h"

#define MT7999_WIFI_DEBUGSOP_DUMP_VERSION "20260408"
const struct wlan_dbg_command mt7999_cb_infra_a[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_a = {
	"PSOP_9_1_A", "SectionA - cb_infra vlp",
	0, ARRAY_SIZE(mt7999_cb_infra_a),
	mt7999_cb_infra_a
};

const struct wlan_dbg_command mt7999_cb_infra_b[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_b = {
	"PSOP_9_1_B", "SectionB - cb_infra vcore on",
	0, ARRAY_SIZE(mt7999_cb_infra_b),
	mt7999_cb_infra_b
};

const struct wlan_dbg_command mt7999_cb_infra_c[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_c = {
	"PSOP_9_1_C", "SectionC - cb_infra off, read check ok",
	0, ARRAY_SIZE(mt7999_cb_infra_c),
	mt7999_cb_infra_c
};

const struct wlan_dbg_command mt7999_cb_infra_d[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_d = {
	"PSOP_9_1_D", "SectionD - pcie",
	0, ARRAY_SIZE(mt7999_cb_infra_d),
	mt7999_cb_infra_d
};

const struct wlan_dbg_command mt7999_cb_infra_e[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_e = {
	"PSOP_9_1_E", "SectionE - cbtop CR",
	0, ARRAY_SIZE(mt7999_cb_infra_e),
	mt7999_cb_infra_e
};

const struct wlan_dbg_command mt7999_cb_infra_g[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_g = {
	"PSOP_9_1_G", "SectionG - dma dbg_ctl",
	0, ARRAY_SIZE(mt7999_cb_infra_g),
	mt7999_cb_infra_g
};

const struct wlan_dbg_command mt7999_cb_infra_h[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_h = {
	"PSOP_9_1_H", "SectionH - cb_infra_mbu",
	0, ARRAY_SIZE(mt7999_cb_infra_h),
	mt7999_cb_infra_h
};

const struct wlan_dbg_command mt7999_cb_infra_i[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_i = {
	"PSOP_9_1_I", "SectionI - cb_infra_bus (cb_infra_off_dma_bcrm)",
	0, ARRAY_SIZE(mt7999_cb_infra_i),
	mt7999_cb_infra_i
};

const struct wlan_dbg_command mt7999_cb_infra_j[] = {
	/* write, w_addr, mask, value, read, r_addr*/
};

const struct wlan_dump_list mt7999_dump_list_cb_infra_j = {
	"PSOP_9_1_J", "SectionJ - pcie phy",
	0, ARRAY_SIZE(mt7999_cb_infra_j),
	mt7999_cb_infra_j
};

const struct wlan_dbg_command mt7999_wf_top_a[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b00, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b04, 0, 0x0, FALSE, 0},
	{TRUE, 0x20060b08, 0, 0x0, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x1, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x2, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x4, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x5, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x6, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x7, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x8, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x9, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x3a, TRUE, 0x20060b10},
};

const struct wlan_dump_list mt7999_dump_list_wf_top_a = {
	"PSOP_3_1_A", "SectionA - Dump wf_top_cfg_vlp monflg (Platform part)",
	10, ARRAY_SIZE(mt7999_wf_top_a),
	mt7999_wf_top_a
};

const struct wlan_dbg_command mt7999_wf_top_b[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b18, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b1c, 0, 0x0, FALSE, 0},
	{TRUE, 0x20023600, 0, 0x0, TRUE, 0x20023638},
};

const struct wlan_dump_list mt7999_dump_list_wf_top_b = {
	"PSOP_3_1_B", "SectionB - Dump wf_top_cfg_von monflg (Platform part)",
	1, ARRAY_SIZE(mt7999_wf_top_b),
	mt7999_wf_top_b
};

const struct wlan_dbg_command mt7999_wf_top_c[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b00, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b04, 0, 0x0, FALSE, 0},
	{TRUE, 0x20060b08, 0, 0x2, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x3, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0xb, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0xa, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0xe, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0xf, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x10, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x11, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x12, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x13, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x14, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x15, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x16, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x17, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x18, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x19, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x1a, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x1b, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x1c, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x1d, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x1e, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x1f, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x20, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x21, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x22, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x23, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x24, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x25, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x26, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x27, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x28, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x29, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x2a, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x2b, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x2c, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x2d, TRUE, 0x20060b10},
	{TRUE, 0x20060b08, 0, 0x2e, TRUE, 0x20060b10},
};

const struct wlan_dump_list mt7999_dump_list_wf_top_c = {
	"PSOP_3_1_C", "SectionC - Dump wf_top_cfg_vlp monflg (Radio part)",
	37, ARRAY_SIZE(mt7999_wf_top_c),
	mt7999_wf_top_c
};

const struct wlan_dbg_command mt7999_wf_top_d[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b18, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b1c, 0, 0x0, FALSE, 0},
	{TRUE, 0x20023600, 0, 0x0, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x1, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x2, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x3, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x6, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x7, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x8, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x9, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0xa, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0xb, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0xc, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0xd, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0xe, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0xf, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x10, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x11, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x12, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x13, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x14, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x15, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x16, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x17, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x18, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x19, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x1a, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x1b, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x1c, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x1d, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x1e, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x1f, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x20, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x21, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x22, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x23, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x24, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x25, TRUE, 0x20023638},
	{TRUE, 0x20023600, 0, 0x26, TRUE, 0x20023638},
};

const struct wlan_dump_list mt7999_dump_list_wf_top_d = {
	"PSOP_3_1_D", "SectionD - Dump wf_top_cfg_von monflg (Radio part)",
	37, ARRAY_SIZE(mt7999_wf_top_d),
	mt7999_wf_top_d
};

const struct wlan_dbg_command mt7999_wf_top_e[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x7c400218, 0, 0x87000000, FALSE, 0},
	{TRUE, 0x7c702d08, 0, 0xc0000000, FALSE, 0},
	{TRUE, 0x7c702d0c, 0, 0x1, FALSE, 0},
	{TRUE, 0x7c704700, 0, 0x0, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x1, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x2, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x3, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x4, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x5, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x6, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x7, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x8, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x9, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0xa, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0xb, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0xc, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0xd, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000000, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000001, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000002, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000003, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000004, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000005, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000006, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000007, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000008, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x10000009, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000000, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000001, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000002, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000003, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000004, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000005, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000006, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000007, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000008, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x20000009, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000000, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000001, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000002, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000003, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000004, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000005, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000006, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000007, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000008, TRUE, 0x7c702f08},
	{TRUE, 0x7c704700, 0, 0x30000009, TRUE, 0x7c702f08},
};

const struct wlan_dump_list mt7999_dump_list_wf_top_e = {
	"PSOP_3_1_E", "SectionE - Dump wf_top_slpprot_von monflg",
	44, ARRAY_SIZE(mt7999_wf_top_e),
	mt7999_wf_top_e
};

const struct wlan_dbg_command mt7999_wf_bus_a[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b28, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b2c, 0, 0x3, FALSE, 0},
	{TRUE, 0x20023618, 0, 0x1, FALSE, 0},
	{TRUE, 0x2002361c, 0, 0x68cd931, FALSE, 0},
	{TRUE, 0x20060b34, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b30, 0, 0x0, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x1, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_bus_a = {
	"PSOP_4_1_A", "SectionA - Dump MCU IDLE DBG info",
	2, ARRAY_SIZE(mt7999_wf_bus_a),
	mt7999_wf_bus_a
};

const struct wlan_dbg_command mt7999_wf_bus_b[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b34, 0, 0x3, TRUE, 0x2002362c},
	{TRUE, 0x20023628, 0, 0x10001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x20001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x30001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x40001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x50001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x60001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x70001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x80001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x90001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0xa0001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0xb0001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0xc0001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0xd0001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0xe0001, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x10002, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x20002, TRUE, 0x20023644},
	{TRUE, 0x20023628, 0, 0x30002, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_bus_b = {
	"PSOP_4_1_B", "SectionB - Dump VDNR timeout host side info",
	18, ARRAY_SIZE(mt7999_wf_bus_b),
	mt7999_wf_bus_b
};

const struct wlan_dbg_command mt7999_wf_bus_c[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x7c400218, 0, 0x810f0000, FALSE, 0},
	{FALSE, 0, 0, 0, TRUE, 0x7c700408},
	{FALSE, 0, 0, 0, TRUE, 0x7c70040c},
	{FALSE, 0, 0, 0, TRUE, 0x7c700410},
	{FALSE, 0, 0, 0, TRUE, 0x7c700414},
	{FALSE, 0, 0, 0, TRUE, 0x7c700418},
	{FALSE, 0, 0, 0, TRUE, 0x7c70041c},
	{FALSE, 0, 0, 0, TRUE, 0x7c700420},
	{FALSE, 0, 0, 0, TRUE, 0x7c700424},
	{FALSE, 0, 0, 0, TRUE, 0x7c700428},
	{FALSE, 0, 0, 0, TRUE, 0x7c70042c},
	{FALSE, 0, 0, 0, TRUE, 0x7c700430},
	{FALSE, 0, 0, 0, TRUE, 0x7c700434},
	{FALSE, 0, 0, 0, TRUE, 0x7c700438},
	{FALSE, 0, 0, 0, TRUE, 0x7c70043c},
	{FALSE, 0, 0, 0, TRUE, 0x7c700440},
	{FALSE, 0, 0, 0, TRUE, 0x7c700444},
	{FALSE, 0, 0, 0, TRUE, 0x7c700448},
	{FALSE, 0, 0, 0, TRUE, 0x7c700000},
};

const struct wlan_dump_list mt7999_dump_list_wf_bus_c = {
	"PSOP_4_1_C", "SectionC - Dump VDNR timeout wf side info",
	18, ARRAY_SIZE(mt7999_wf_bus_c),
	mt7999_wf_bus_c
};

const struct wlan_dbg_command mt7999_wf_bus_d[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b34, 0, 0x0, FALSE, 0},
	{TRUE, 0x20060b30, 0, 0x0, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x10, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x1, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x11, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x2, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x12, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x3, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x13, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x4, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x14, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x5, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x15, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x25, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x6, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x16, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x26, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x7, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x17, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x8, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x18, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_bus_d = {
	"PSOP_4_1_D", "SectionD - Dump AHB APB timeout info",
	20, ARRAY_SIZE(mt7999_wf_bus_d),
	mt7999_wf_bus_d
};

const struct wlan_dbg_command mt7999_wf_bus_e[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b34, 0, 0x2, FALSE, 0},
	{TRUE, 0x20060b30, 0, 0x0, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x1, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x2, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x3, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x4, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x5, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x6, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x7, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x8, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0x9, TRUE, 0x20023644},
	{TRUE, 0x20060b30, 0, 0xa, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_bus_e = {
	"PSOP_4_1_E", "SectionE - Dump MCU GALS DBG info",
	11, ARRAY_SIZE(mt7999_wf_bus_e),
	mt7999_wf_bus_e
};

const struct wlan_dbg_command mt7999_wf_bus_f[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b34, 0, 0x7, TRUE, 0x20023644},
	{TRUE, 0x20060b18, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b2c, 0, 0x9, FALSE, 0},
	{TRUE, 0x20060b3c, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b38, 0, 0x0, TRUE, 0x20023638},
	{TRUE, 0x20060b3c, 0, 0x0, FALSE, 0},
	{TRUE, 0x20060b38, 0, 0x0, TRUE, 0x20023638},
	{TRUE, 0x20060b38, 0, 0x1, TRUE, 0x20023638},
};

const struct wlan_dump_list mt7999_dump_list_wf_bus_f = {
	"PSOP_4_1_F", "SectionF - Dump WF2AP info",
	4, ARRAY_SIZE(mt7999_wf_bus_f),
	mt7999_wf_bus_f
};

const struct wlan_dbg_command mt7999_wf_mcu_hostcsr_a[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20060b28, 0, 0x1, FALSE, 0},
	{TRUE, 0x20060b2c, 0, 0x3, FALSE, 0},
	{TRUE, 0x20023618, 0, 0x1, FALSE, 0},
	{TRUE, 0x2002361c, 0, 0x56a94a8, FALSE, 0},
	{TRUE, 0x20023624, 0, 0x0, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x1, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x2, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x3, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x4, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x5, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x6, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x7, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x8, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x9, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0xa, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0xb, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0xc, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0xd, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0xe, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0xf, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x10, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x11, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x12, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x13, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x14, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x15, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x16, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x17, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x18, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x19, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x1a, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x1b, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x1c, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x1d, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x1e, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x1f, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x20, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x21, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x22, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x23, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x24, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x25, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x26, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x27, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x28, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x29, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x2a, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x2b, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x2c, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x2d, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x2e, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x2f, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x30, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x31, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x32, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x33, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x34, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x35, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x36, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x37, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x38, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x39, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x3a, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x3b, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x3c, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x3d, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x3e, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x3f, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x40, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x41, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x42, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x43, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x44, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x45, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x46, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x47, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x48, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x49, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x4a, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x4b, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x4c, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x4d, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x4e, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x4f, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x50, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x51, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x52, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x53, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x54, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x55, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x56, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x57, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x58, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x59, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x5a, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x5b, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x5c, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x5d, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x5e, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x5f, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x60, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x61, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x62, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x63, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x64, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x65, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x66, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x67, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x68, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x69, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x6a, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x6b, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x6c, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x6d, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x6e, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x6f, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x70, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x71, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x72, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x73, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x74, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x75, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x76, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x77, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x78, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x79, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x7a, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x7b, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x7c, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x7d, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x7e, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x7f, TRUE, 0x20023644},
	{TRUE, 0x20023624, 0, 0x100, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_mcu_hostcsr_a = {
	"PSOP_4_2_A", "SectionA - Dump WFMCU PC trace log",
	129, ARRAY_SIZE(mt7999_wf_mcu_hostcsr_a),
	mt7999_wf_mcu_hostcsr_a
};

const struct wlan_dbg_command mt7999_wf_mcu_hostcsr_b[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20023618, 0, 0x1, FALSE, 0},
	{TRUE, 0x2002361c, 0, 0x46890a0, FALSE, 0},
	{TRUE, 0x2002360c, 0, 0x0, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x1, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x2, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x3, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x4, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x5, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x6, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x7, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x8, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x9, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0xa, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0xb, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0xc, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0xd, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0xe, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0xf, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x10, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x11, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x12, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x13, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x14, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x15, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x16, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x17, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x18, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x19, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x1a, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x1b, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x1c, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x1d, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x1e, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x1f, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x20, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x21, TRUE, 0x20023644},
	{TRUE, 0x2002360c, 0, 0x22, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_mcu_hostcsr_b = {
	"PSOP_4_2_B", "SectionB - Dump WFMCU PC_log",
	35, ARRAY_SIZE(mt7999_wf_mcu_hostcsr_b),
	mt7999_wf_mcu_hostcsr_b
};

const struct wlan_dbg_command mt7999_wf_mcu_hostcsr_c[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20023618, 0, 0x1, FALSE, 0},
	{TRUE, 0x2002361c, 0, 0x4e992a4, FALSE, 0},
	{TRUE, 0x20023614, 0, 0x0, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x1, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x2, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x3, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x4, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x5, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x6, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x7, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x8, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x9, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0xa, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0xb, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0xc, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0xd, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0xe, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0xf, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x10, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x11, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x12, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x13, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x14, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x15, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x16, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x17, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x18, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x19, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x1a, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x1b, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x1c, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x1d, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x1e, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x1f, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x20, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x21, TRUE, 0x20023644},
	{TRUE, 0x20023614, 0, 0x22, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_mcu_hostcsr_c = {
	"PSOP_4_2_C", "SectionC - Dump WFMCU LR_log",
	35, ARRAY_SIZE(mt7999_wf_mcu_hostcsr_c),
	mt7999_wf_mcu_hostcsr_c
};

const struct wlan_dbg_command mt7999_wf_mcu_hostcsr_d[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20023620, 0, 0x1000, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1001, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1002, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1003, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1004, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1005, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1006, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1007, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1008, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1009, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x100a, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x100b, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x100c, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x100d, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x100e, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x100f, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1010, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1011, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1012, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1013, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1014, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1015, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1016, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1017, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1018, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1019, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x101a, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x101b, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x101c, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x101d, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x101e, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x101f, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_mcu_hostcsr_d = {
	"PSOP_4_2_D", "SectionD - Dump WFMCU Current PC and GPR",
	32, ARRAY_SIZE(mt7999_wf_mcu_hostcsr_d),
	mt7999_wf_mcu_hostcsr_d
};

const struct wlan_dbg_command mt7999_wf_mcu_hostcsr_e[] = {
	/* write, w_addr, mask, value, read, r_addr*/
	{TRUE, 0x20023620, 0, 0x0, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x1, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x2, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x3, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x4, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x5, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x6, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x7, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x8, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x9, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0xa, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0xb, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0xc, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0xd, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0xe, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0xf, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x10, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x11, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x12, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x13, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x14, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x15, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x16, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x17, TRUE, 0x20023644},
	{TRUE, 0x20023620, 0, 0x18, TRUE, 0x20023644},
};

const struct wlan_dump_list mt7999_dump_list_wf_mcu_hostcsr_e = {
	"PSOP_4_2_E", "SectionE - Dump WFMCU Current CSR",
	25, ARRAY_SIZE(mt7999_wf_mcu_hostcsr_e),
	mt7999_wf_mcu_hostcsr_e
};
