/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef __THERMAL_HINT_H__
#define __THERMAL_HINT_H__

typedef void (*ThermalHintFuncPtr)(int);
extern void cm_thermal_hint_register(ThermalHintFuncPtr func);
extern void cm_thermal_hint_unregister(void);

extern int ext_thermal_hint_register(const char *module_name, ThermalHintFuncPtr func);
extern int ext_thermal_hint_unregister(const char *module_name);

extern int mtk_thermal_hint_notify_register(const char *source, struct notifier_block *nb);
extern int mtk_thermal_hint_notify_unregister(const char *source, struct notifier_block *nb);
extern void thermal_hint_notify(unsigned int source, unsigned int enable);
extern int get_thermal_hint(int *hint);
#endif
