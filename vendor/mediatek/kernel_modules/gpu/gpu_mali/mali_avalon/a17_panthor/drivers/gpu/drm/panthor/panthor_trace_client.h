/* SPDX-License-Identifier: GPL-2.0 OR MIT */
/* Copyright 2025 ARM Limited. All rights reserved. */

#undef TRACE_SYSTEM
#define TRACE_SYSTEM panthor_client

#if !defined(_PANTHOR_TRACE_CLIENT_H) || defined(TRACE_HEADER_MULTI_READ)
#define _PANTHOR_TRACE_CLIENT_H

#include <linux/tracepoint.h>
#include <linux/device.h>

#include <drm/drm_file.h>

#include "panthor_device.h"

DECLARE_EVENT_CLASS(panthor_client,
	TP_PROTO(struct panthor_device *ptdev, struct panthor_file *pfile),
	TP_ARGS(ptdev, pfile),
	TP_STRUCT__entry(
		__string(dev, dev_name(ptdev->base.dev))
		__field(u64, client_id)
		),
	TP_fast_assign(
		__assign_str(dev);
		__entry->client_id = pfile->drm_file->client_id;
		),
	TP_printk("dev=%s, client_id=%llu", __get_str(dev), __entry->client_id)
);

DEFINE_EVENT(panthor_client, panthor_client_create,
	TP_PROTO(struct panthor_device *ptdev, struct panthor_file *pfile),
	TP_ARGS(ptdev, pfile)
);

DEFINE_EVENT(panthor_client, panthor_client_destroy,
	TP_PROTO(struct panthor_device *ptdev, struct panthor_file *pfile),
	TP_ARGS(ptdev, pfile)
);

#endif /* _PANTHOR_TRACE_CLIENT_H */

/* In case of ddk_module, kernel base has to be overridden */
#ifndef PANTHOR_TRACE_BASE
#define PANTHOR_TRACE_BASE ../../drivers/gpu/drm/panthor
#endif

#undef TRACE_INCLUDE_PATH
#define TRACE_INCLUDE_PATH PANTHOR_TRACE_BASE
#undef TRACE_INCLUDE_FILE
#define TRACE_INCLUDE_FILE panthor_trace_client
#include <trace/define_trace.h>
