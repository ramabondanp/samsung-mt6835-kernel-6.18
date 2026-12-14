// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#include <linux/clk.h>
#include <linux/errno.h>
//#include <linux/io.h>

#include "mtk_disp_mbrain.h"
#include "mtk_drm_drv.h"
#include "mtk_debug.h"

#define KEY_LENGTH 16
#define KEY_STR_LENGTH (KEY_LENGTH * 2 + 1)

static void (*notify_callback)(enum MB_DISP_EVENT event, void *data);
int disp_mb_register(void (*callback)(enum MB_DISP_EVENT event, void *data))
{
	notify_callback = callback;
	pr_info("DISP_MB %s done\n", __func__);
	return 0;
}
EXPORT_SYMBOL(disp_mb_register);

int disp_mb_unregister(void)
{
	pr_info("DISP_MB");

	return 0;
}
EXPORT_SYMBOL(disp_mb_unregister);

int disp_mb_event_trigger(struct mb_disp_data *mb_data)
{
	if (notify_callback == NULL) {
		pr_info("error: DISP_MB No callback registered\n");
		return -EINVAL;
	}

	if (!mb_data) {
		pr_info("error: DISP_MB mb_data is NULL");
		return -EINVAL;
	}

	if (mb_data->event < 0 || mb_data->event >= DISP_EVENT_MAX) {
		pr_info("error: DISP_MB invalid event id\n");
		return -EINVAL;
	}

	mb_data->disp_clk_normal = 624000000;
	mb_data->disp_power_normal = 725;
	mb_data->disp_clk_cur = 624000000;
	mb_data->disp_power_cur = 725;

	pr_info("DISP_MB %s event:%d\n", __func__, mb_data->event);

	notify_callback(mb_data->event, mb_data);

	return 0;
}
EXPORT_SYMBOL(disp_mb_event_trigger);

static void generate_key_str(char *key_str)
{
	unsigned char key_bytes[KEY_LENGTH];
	int l;

	// generate random bytes
	get_random_bytes(key_bytes, KEY_LENGTH);

	// convert bytes to hexadecimal string
	for (int i = 0; i < KEY_LENGTH; ++i) {
		l = snprintf(&key_str[i * 2], 3, "%02X", key_bytes[i]);
		if (l < 0)
			DDPMSG("%s snprintf failed for key_bytes[%d]\n", __func__, i);
	}
}

void mtk_drm_trigger_mbrain(unsigned int mtk_crtc_id,
	enum MB_DISP_EVENT event,
	enum MB_DISP_REQ_TYPE req_type)
{
	struct mb_disp_data mb_data = { 0 };
	char key_str[KEY_STR_LENGTH];

	generate_key_str(key_str);

	DDPMSG("%s[%d]Generated key:%s, crtc%u event:%d\n", __func__, __LINE__,
		key_str, mtk_crtc_id, event);

	mb_data.mtk_crtc_id = mtk_crtc_id;
	mb_data.event = event;
	mb_data.req_type = req_type;
	int len = snprintf(mb_data.identity_info, sizeof(mb_data.identity_info),
		"AN-CRTC%d-DISP_MTK_DISPLAY_TIMEOUT-key_%s",
		mb_data.mtk_crtc_id, key_str);
	if (len < 0 || len >= sizeof(mb_data.identity_info))
		DDPPR_ERR("%s[%d]: snprintf return error", __func__, __LINE__);
	mb_data.identity_info[sizeof(mb_data.identity_info) - 1] = '\0';

	disp_mb_event_trigger(&mb_data);
}
EXPORT_SYMBOL(mtk_drm_trigger_mbrain);

