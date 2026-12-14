/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */

#ifndef _PLATFORM_MT6995_POS_H_
#define _PLATFORM_MT6995_POS_H_

#include <linux/types.h>

int consys_emi_set_remapping_reg_mt6995_atf(phys_addr_t con_emi_base_addr,
	phys_addr_t md_shared_emi_base_addr, phys_addr_t gps_emi_base_addr);

bool consys_is_rc_mode_enable_mt6995(void);
int consys_conninfra_on_power_ctrl_mt6995(unsigned int enable);
int consys_polling_chipid_mt6995(void);
int connsys_d_die_cfg_mt6995(void);
int connsys_spi_master_cfg_mt6995(unsigned int curr_status, unsigned int next_status);
int consys_conninfra_wakeup_mt6995(void);
int consys_conninfra_sleep_mt6995(void);
void connsys_afe_sw_patch_mt6995_atf(void);
int connsys_subsys_pll_initial_mt6995(void);
int connsys_low_power_setting_mt6995(unsigned int curr_status, unsigned int next_status);
int consys_subsys_status_update_mt6995(bool on, int radio);

int consys_spi_read_mt6995(
	enum sys_spi_subsystem subsystem, unsigned int addr, unsigned int *data);
int consys_spi_write_mt6995(
	enum sys_spi_subsystem subsystem, unsigned int addr, unsigned int data);
int consys_spi_update_bits_mt6995(
	enum sys_spi_subsystem subsystem, unsigned int addr, unsigned int data, unsigned int mask);


#endif /* _PLATFORM_MT6995_POS_H_ */
