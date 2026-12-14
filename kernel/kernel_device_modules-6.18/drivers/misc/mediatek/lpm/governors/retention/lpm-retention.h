/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2025 MediaTek Inc.
 */
#ifndef __LPM_RETENTION_H__
#define __LPM_RETENTION_H__

#if IS_ENABLED(CONFIG_MTK_CPU_RETENTION_SUPPORT)
#define RETEN_NAME_LEN	15

#define RETENTION_CPU_OFF			(0x0u)
#define RETENTION_CPU_DEBOUNCE			(0x7u)

#define MT_RET_SMC_ACT_DEBOUNCE_GET		(0)
#define MT_RET_SMC_ACT_DEBOUNCE_SET		(1)
#define MT_RET_SMC_ACT_DEBOUNCE_SUPPORTED	(2)

#define MT_RET_SMC_DSU_FC			(0)
#define MT_RET_SMC_DSU_FL			(1)

struct reten_governor {
	char			name[RETEN_NAME_LEN];
	struct list_head	governor_list;
	uint32_t		rating;
	bool			reten_enabled;
	int (*enable)		(int cpu);
	int (*disable)		(int cpu);
	int (*select_update)	(struct cpuidle_device *dev, int last_cstate);
	int (*reflect_update)	(struct cpuidle_device *dev, s64 shallow_state_ns);
	int (*toggle)		(struct cpuidle_device *dev, bool *reten_enabled);
	bool (*get_status)	(int cpu);
	int (*init)		(void);
};

int cpu_reten_control(uint32_t action, bool enabled);
int reten_enable_device(int cpu);
int reten_disable_device(int cpu);
int reten_select_update(struct cpuidle_device *dev, int last_cstate);
int reten_reflect_update(struct cpuidle_device *dev, s64 shallow_state_ns);
int reten_toggle(struct cpuidle_device *dev);
int reten_register_governor(struct reten_governor *gov);
bool reten_get_status(void);
void reten_set_status(uint32_t en);
int v1_governor_init(void);
int v2_governor_init(void);
int reten_gov_init(void);
#endif
#endif /* __LPM_RETEN_H__ */

