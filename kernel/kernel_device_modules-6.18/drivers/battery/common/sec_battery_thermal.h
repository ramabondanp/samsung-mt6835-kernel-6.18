/*
 * sec_battery_thermal.h
 * Samsung Mobile Battery Header
 *
 *
 * Copyright (C) 2026 Samsung Electronics, Inc.
 *
 *
 * This software is licensed under the terms of the GNU General Public
 * License version 2, as published by the Free Software Foundation, and
 * may be copied, distributed, and modified under those terms.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 */

#ifndef __SEC_BATTERY_THERMAL_H
#define __SEC_BATTERY_THERMAL_H __FILE__

extern int sec_bat_get_temp_by_temp_control_source(struct sec_battery_info *battery, int tcs);
#if IS_ENABLED(CONFIG_DIRECT_CHARGING)
extern int sec_bat_set_dchg_current(struct sec_battery_info *battery, int power_type, int pt);
#endif

#endif /* __SEC_BATTERY_THERMAL_H */
