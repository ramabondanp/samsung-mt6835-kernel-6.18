#ifndef __MTK_PLATFORM_LOGBUFFER_REDIRECT_H__
#define __MTK_PLATFORM_LOGBUFFER_REDIRECT_H__

#include <drm/drm_print.h>
#include <linux/device.h>
#include "panthor_device.h"
#include "mtk_platform_logbuffer.h"

static inline struct panthor_device *panthor_dev_from_drm(struct drm_device *drm)
{
    return container_of(drm, struct panthor_device, base);
}

/* --------------------------------------------------------------------------
 * drm_err
 * -------------------------------------------------------------------------- */

#undef drm_err
#define drm_err(drm, fmt, ...) \
    do { \
        mtk_logbuffer_type_print(panthor_dev_from_drm(drm), \
            MTK_LOGBUFFER_TYPE_EXCEPTION | MTK_LOGBUFFER_TYPE_CRITICAL, \
            fmt, ##__VA_ARGS__); \
            __drm_printk((drm), err,, "*ERROR* " fmt, ##__VA_ARGS__); \
    } while (0)

/* --------------------------------------------------------------------------
 * drm_warn
 * -------------------------------------------------------------------------- */

#undef drm_warn
#define drm_warn(drm, fmt, ...) \
    do { \
        mtk_logbuffer_type_print(panthor_dev_from_drm(drm), \
            MTK_LOGBUFFER_TYPE_EXCEPTION | MTK_LOGBUFFER_TYPE_CRITICAL, \
            fmt, ##__VA_ARGS__); \
            __drm_printk((drm), warn,, fmt, ##__VA_ARGS__); \
    } while (0)

#endif /* __MTK_PLATFORM_LOGBUFFER_REDIRECT_H__ */
