// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2024 MediaTek Inc.
 */

#ifndef __MTK_PLATFORM_MALI_EVENT_H__
#define __MTK_PLATFORM_MALI_EVENT_H__

enum FENCE_TYPE {
    FENCE_TYPE_INTERNAL, // mali driver internal fence ex: glFinish
    FENCE_TYPE_KCPU_QUEUE, // external fence from kcpu queue ex: graphic buffer fence
    FENCE_TYPE_DEBUG_FW_INTERNAL_ERROR, // notify oops event through mbrain to track oops issue
};

enum DEVICE_LOST_TYPE {
    // report device lost
    DEVICE_LOST_GROUP_STATE_FATAL_FAULT,
    DEVICE_LOST_GROUP_STATE_TIMEDOUT,
    DEVICE_LOST_GROUP_STATE_QUEUE_FAULT
};

#endif /* __MTK_PLATFORM_MALI_EVENT_H__ */