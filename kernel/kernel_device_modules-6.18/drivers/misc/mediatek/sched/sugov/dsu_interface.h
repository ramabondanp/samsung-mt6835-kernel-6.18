/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2022 MediaTek Inc.
 */
#ifndef _DSU_INTERFACE_H
#define _DSU_INTERFACE_H

#define PELT_SUM_OFFSET 0x60
#define PELT_WET_OFFSET 0x64
#define DSU_DVFS_VOTE_EAS_1 0x20
#define EAS_DSU_CRTL_OFFSET 0x1C

extern bool PERCORE_L3_BW;

void __iomem *get_clkg_sram_base_addr(void);
void __iomem *get_l3ctl_sram_base_addr(void);
void __iomem *get_cdsu_sram_base_addr(void);
unsigned int get_wl(unsigned int wl_idx);
void update_pelt_data(unsigned int pelt_weight, unsigned int pelt_sum);
int dsu_pwr_freq_init(void);
int dsu_pwr_swpm_init(void);
int dsu_freq_init(void);
unsigned int *init_volt_ctrl_info(void);
unsigned int *get_volt_ctrl_info(void);
unsigned int *init_mtk_dsu_coef(void);
unsigned int *get_mtk_dsu_coef(void);
extern bool is_l3ctl_support(void);
extern bool is_dfg_support(void);

/* DSU percentage control constants */
#define EPP_AGGR_MIN 0
#define EPP_AGGR_MAX 30
#define EPP_AGGR_DISABLED -1
#define EPP_AGGR_BASE_VALUE 40
#define EPP_AGGR_HINT_TYPE 0 /* 0: normal, fixed; 1: proactive mode */

void set_epp_hint(int gear_index, int val);
void set_epp_hint_type(unsigned int);
int get_epp_hint(int gear_index);
int get_epp_hint_type(void);
#endif
