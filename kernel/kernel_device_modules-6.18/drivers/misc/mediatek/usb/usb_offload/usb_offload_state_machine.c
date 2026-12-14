// SPDX-License-Identifier: GPL-2.0
/*
 * MTK USB Offload State Machine
 * *
 * Copyright (c) 2025 MediaTek Inc.
 * Author: Yu-chen.Liu <yu-chen.liu@mediatek.com>
 */

#include "usb_offload.h"


#define state_machine_log(fmt, args...) do { \
	if (1) \
		pr_info("UO, [STATE MACHINE]" fmt,  ## args); \
	} while (0)

struct state_machine {
	const char *name;
	int allow_table[UO_ACT_NUM];
};

static struct state_machine states[UO_STA_NUM] = {
	[UO_STA_DETACHED] = {
		.name = "##DETACHED",
		.allow_table = {
			[UO_ACT_ATTACH]  = UO_STA_ATTACHED,
			[UO_ACT_DETACH]  = UO_STA_DETACHED,
			[UO_ACT_OPEN]	 = UO_STA_INVALID,
			[UO_ACT_RELEASE] = UO_STA_INVALID,
			[UO_ACT_INIT]    = UO_STA_INVALID,
			[UO_ACT_DEINIT]  = UO_STA_INVALID,
			[UO_ACT_ENABLE]  = UO_STA_INVALID,
			[UO_ACT_DISABLE] = UO_STA_INVALID,
			[UO_ACT_DSPSTOP] = UO_STA_INVALID},
	},
	[UO_STA_ATTACHED] = {
		.name = "##ATTACHED",
		.allow_table = {
			[UO_ACT_ATTACH]  = UO_STA_ATTACHED,
			[UO_ACT_DETACH]  = UO_STA_DETACHED,
			[UO_ACT_OPEN]	 = UO_STA_READY,
			[UO_ACT_RELEASE] = UO_STA_INVALID,
			[UO_ACT_INIT]    = UO_STA_INVALID,
			[UO_ACT_DEINIT]  = UO_STA_INVALID,
			[UO_ACT_ENABLE]  = UO_STA_INVALID,
			[UO_ACT_DISABLE] = UO_STA_INVALID,
			[UO_ACT_DSPSTOP] = UO_STA_INVALID},
	},
	[UO_STA_READY] = {
		.name = "##READY",
		.allow_table = {
			[UO_ACT_ATTACH]  = UO_STA_READY,
			[UO_ACT_DETACH]  = UO_STA_DETACHED,
			[UO_ACT_OPEN]	 = UO_STA_INVALID,
			[UO_ACT_RELEASE] = UO_STA_ATTACHED,
			[UO_ACT_INIT]    = UO_STA_INITED,
			[UO_ACT_DEINIT]  = UO_STA_INVALID,
			[UO_ACT_ENABLE]  = UO_STA_INVALID,
			[UO_ACT_DISABLE] = UO_STA_INVALID,
			[UO_ACT_DSPSTOP]  = UO_STA_INVALID},
	},
	[UO_STA_INITED] = {
		.name = "##INITED",
		.allow_table = {
			[UO_ACT_ATTACH]  = UO_STA_INITED,
			[UO_ACT_DETACH]  = UO_STA_READY,
			[UO_ACT_OPEN]	 = UO_STA_INVALID,
			[UO_ACT_RELEASE] = UO_STA_READY,
			[UO_ACT_INIT]    = UO_STA_INVALID,
			[UO_ACT_DEINIT]  = UO_STA_READY,
			[UO_ACT_ENABLE]  = UO_STA_STREAMING,
			[UO_ACT_DISABLE] = UO_STA_INVALID,
			[UO_ACT_DSPSTOP] = UO_STA_READY},
	},
	[UO_STA_STREAMING] = {
		.name = "##STREAMING",
		.allow_table = {
			[UO_ACT_ATTACH]  = UO_STA_STREAMING,
			[UO_ACT_DETACH]  = UO_STA_INITED,
			[UO_ACT_OPEN]	 = UO_STA_INVALID,
			[UO_ACT_RELEASE] = UO_STA_INITED,
			[UO_ACT_INIT]    = UO_STA_INVALID,
			[UO_ACT_DEINIT]  = UO_STA_INVALID,
			[UO_ACT_ENABLE]  = UO_STA_STREAMING,
			[UO_ACT_DISABLE] = UO_STA_INITED,
			[UO_ACT_DSPSTOP] = UO_STA_INITED},
	},
};

static const char *act_name[UO_ACT_NUM] = {
	[UO_ACT_ATTACH]  = "#Attach",
	[UO_ACT_DETACH]  = "#Detach",
	[UO_ACT_OPEN]    = "#Open",
	[UO_ACT_RELEASE] = "#Release",
	[UO_ACT_INIT]    = "#INIT",
	[UO_ACT_DEINIT]  = "#DEINIT",
	[UO_ACT_ENABLE]  = "#Enable",
	[UO_ACT_DISABLE] = "#Disable",
	[UO_ACT_DSPSTOP] = "#DSP_STOP",
};

static inline const char *get_sta_name(int sta)
{
	return (sta < UO_STA_NUM && sta >= 0) ? states[sta].name : "##INVALID";
}

static inline const char *get_act_name(int act)
{
	return (act < UO_ACT_NUM && act >= 0) ? act_name[act] : "##INVALID";
}

bool usb_offload_state_match(int candidate)
{
	return (uodev->state == candidate);
}

const char *usb_offload_get_cur_state(void)
{
	return get_sta_name(uodev->state);
}

void usb_offload_state_init(void)
{
	uodev->state = UO_STA_DETACHED;
}

static inline int get_target_state(int cur_state, int action)
{
	if (cur_state >= UO_STA_NUM || cur_state < 0 ||	action >= UO_ACT_NUM || action < 0)
		return -EINVAL;
	return states[cur_state].allow_table[action];
}

static inline bool state_valid(int state)
{
	return (state >= 0 && state < UO_STA_INVALID);
}

int usb_offload_state_check(int action)
{
	int target_state = get_target_state(uodev->state, action);

	if (!state_valid(target_state)) {
		state_machine_log("[Invalid] %s in %s\n", get_act_name(action), get_sta_name(uodev->state));
		return -EOPNOTSUPP;
	} else
		return 0;
}

void usb_offload_state_transition(int action)
{
	int target_state = get_target_state(uodev->state, action);

	if (!state_valid(target_state)) {
		state_machine_log("[Invalid] %s in %s\n", get_act_name(action), get_sta_name(uodev->state));
	} else {
		state_machine_log("[TRANSITION] %s >> (%s -> %s)\n",
			get_act_name(action), get_sta_name(uodev->state), get_sta_name(target_state));
		uodev->state = target_state;
	}
}

void usb_offload_auto_action_notify(int action)
{
	state_machine_log("[Auto Trigger] %s in %s\n", get_act_name(action), get_sta_name(uodev->state));
}
