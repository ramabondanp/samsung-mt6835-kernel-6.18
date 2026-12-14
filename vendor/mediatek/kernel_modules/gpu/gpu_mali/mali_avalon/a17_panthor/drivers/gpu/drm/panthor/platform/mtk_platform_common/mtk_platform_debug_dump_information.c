// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2026 MediaTek Inc.
 */

#include <linux/platform_device.h>
#include <linux/string_choices.h>
#include <drm/drm_file.h>
#include <linux/debugfs.h>
#include "am/panthor_fw.h"
#include "am/panthor_fw_iface.h"
#include "panthor_fw_common.h"
#include "panthor_gpu.h"
#include "panthor_device.h"
#if IS_ENABLED(CONFIG_MALI_MTK_COMMON)
#include <platform/mtk_platform_common.h>
#endif /* CONFIG_MALI_MTK_COMMON */

const char *mtk_am_fw_glb_state_string(struct panthor_am_fw_global_iface *glb_iface, bool req)
{
	static const char *const state_str[] = {
		[GLB_STATE_ACTIVE] = "ACTIVE",
		[GLB_STATE_HALT] = "HALT",
		[GLB_STATE_SLEEP] = "SLEEP",
		[GLB_STATE_SUSPEND] = "SUSPEND"
	};
	u32 state;

	if (req)
		state = GLB_STATE_GET(glb_iface->input->req);
	else
		state = GLB_STATE_GET(glb_iface->output->ack);

	return (state < ARRAY_SIZE(state_str)) ? state_str[state] : "UNKNOWN";
}

void mtk_am_fw_global_status(struct panthor_device *ptdev,
			     const struct mtk_common_debug_args *args)
{
	struct panthor_am_fw_global_iface *glb_iface = panthor_am_fw_get_glb_iface(ptdev);
	/* Resolve caller name from args; fall back to "unknown" when not provided. */
	const char *timeout_msg = (args && (args->flags & MTK_DBG_ARG_FLAG_CALLER) && args->caller) ?
				  args->caller : "unknown";

	drm_info(&ptdev->base, "Power transiton timed out :%s", timeout_msg);

	if (!panthor_has_gpu_access(ptdev)) {
		drm_err(&ptdev->base, "Cannot access GPU");
		return;
	}
	drm_info(&ptdev->base, "GPU_CONTROL.MCU_STATUS %s", panthor_fw_mcu_status(ptdev));
	drm_info(&ptdev->base, "GLB_ACK %x", glb_iface->output->ack);
	drm_info(&ptdev->base, "GLB_REQ %x", glb_iface->input->req);
	drm_info(&ptdev->base, "    GLB_ACK.GLB_STATE %s",
		 mtk_am_fw_glb_state_string(glb_iface, false));
	drm_info(&ptdev->base, "    GLB_REQ.GLB_STATE %s",
		 mtk_am_fw_glb_state_string(glb_iface, true));
	drm_info(&ptdev->base, "    GLB_ACK.IDLE_EVENT %s",
		str_enabled_disabled(glb_iface->output->ack & GLB_IDLE));
	drm_info(&ptdev->base, "    GLB_REQ.IDLE_EVENT %s",
		str_enabled_disabled(glb_iface->input->req & GLB_IDLE));
	drm_info(&ptdev->base, "    GLB_ACK.IDLE_ENABLE %s",
		str_enabled_disabled(glb_iface->output->ack & GLB_IDLE_ENABLE));
	drm_info(&ptdev->base, "    GLB_REQ.IDLE_ENABLE %s",
		str_enabled_disabled(glb_iface->input->req & GLB_IDLE_ENABLE));
	drm_info(&ptdev->base, "    GLB_ACK.YIELD_ENABLE %s",
		str_enabled_disabled(glb_iface->output->ack & GLB_YIELD_ENABLE));
	drm_info(&ptdev->base, "    GLB_REQ.YIELD_ENABLE %s",
		str_enabled_disabled(glb_iface->input->req & GLB_YIELD_ENABLE));
	if (panthor_has_gpu_access(ptdev)) {
		drm_info(&ptdev->base, "DB_MCU %s",
			str_enabled_disabled(!panthor_gpu_db_disabled(ptdev)));
	} else {
		drm_info(&ptdev->base, "Can't check DB_MCU due to AW closed");
		drm_info(&ptdev->base, "Can't check DB_MIRROR due to AW closed");
	}
	drm_info(&ptdev->base, "GLB_IDLE_TIMER_CONFIG %x", glb_iface->input->idle_timer_config);
	drm_info(&ptdev->base, "    YIELD_ON_IDLE %s",
		str_enabled_disabled(glb_iface->input->idle_timer_config &
				     GLB_IDLE_TIMER_CFG_YIELD_ON_IDLE));
	drm_info(&ptdev->base, "    SLEEP_ON_IDLE %s",
		str_enabled_disabled(glb_iface->input->idle_timer_config &
				     GLB_IDLE_TIMER_CFG_SLEEP_ON_IDLE));
	drm_info(&ptdev->base, "    SYNC_WAIT_SYSTEM %s",
		str_enabled_disabled(glb_iface->input->idle_timer_config &
				     GLB_IDLE_TIMER_CFG_SYNC_WAIT_SYSTEM));
}
