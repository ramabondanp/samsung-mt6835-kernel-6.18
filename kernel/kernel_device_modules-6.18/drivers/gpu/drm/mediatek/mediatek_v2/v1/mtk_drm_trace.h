/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */

#ifndef __MTK_DRM_TRACE__
#define __MTK_DRM_TRACE__

#include <linux/trace_events.h>

#include "mtk_drm_ddp_comp.h"

#define DRM_TRACE_ID "2147418112" //0x7FFF0000
#define DRM_TRACE_FPS_ID "2147418113" //(DRM_TRACE_ID + 1)
#define DRM_TRACE_FENCE_ID "2147418114" //(DRM_TRACE_ID + 2)
#define DRM_TRACE_VSYNC_ID "2147418115" //(DRM_TRACE_ID + 3)
#define DRM_TRACE_PKT_POOL_ID "2147418116" //(DRM_TRACE_ID + 4)
#define DRM_TRACE_MSG_QUEUE_ID "2147418117" //(DRM_TRACE_ID + 5)

enum TRACE_PATTERN {
	TRACE_OFF = 0,
	TRACE_ON,
	TRACE_MARK
};

/* MTK_DRM FTRACE */
extern unsigned int g_trace_log;

void mtk_drm_trace_puts(const char *str);
void mtk_drm_print_trace(char *fmt, ...);

#define mtk_drm_trace_begin(fmt, args...) do { \
	if (g_trace_log) \
		mtk_drm_print_trace( \
			"B|%d|"fmt"\n", current->tgid, ##args); \
} while (0)

#define mtk_drm_trace_end(fmt, args...) do { \
	if (g_trace_log) \
		mtk_drm_print_trace( \
			"E|%d|"fmt"\n", current->tgid, ##args); \
} while (0)

#define mtk_drm_trace_async_begin(fmt, args...) do { \
	if (g_trace_log >= 2) \
		mtk_drm_print_trace( \
			"S|%d|"fmt"\n", current->tgid, ##args); \
} while (0)

#define mtk_drm_trace_async_end(fmt, args...) do { \
	if (g_trace_log >= 2) \
		mtk_drm_print_trace( \
			"F|%d|"fmt"\n", current->tgid, ##args); \
} while (0)

#define mtk_drm_trace_c(fmt, args...) do { \
	if (g_trace_log) \
		mtk_drm_print_trace( \
			"C|"fmt"\n", ##args); \
} while (0)

#define drm_trace_tag_start(tag) \
	do { \
		if (g_trace_log) \
			mtk_drm_trace_puts("C|"DRM_TRACE_ID"|"tag"|1\n"); \
	} while (0)

#define drm_trace_tag_end(tag) \
	do { \
		if (g_trace_log) \
			mtk_drm_trace_puts("C|"DRM_TRACE_ID"|"tag"|0\n"); \
	} while (0)

#define drm_trace_tag_start_byid(tag, id) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|1\n", id); \
	} while (0)

#define drm_trace_tag_end_byid(tag, id) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|0\n", id); \
	} while (0)

#define drm_trace_tag_mark(tag) \
	do { \
		if (g_trace_log) { \
			mtk_drm_trace_puts("C|"DRM_TRACE_ID"|"tag"|1\n"); \
			mtk_drm_trace_puts("C|"DRM_TRACE_ID"|"tag"|0\n"); \
		} \
	} while (0)

#define drm_trace_tag_mark_bycrtc(tag, crtc_index) \
	do { \
		if (g_trace_log) { \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag" crtc%d|1\n", crtc_index); \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag" crtc%d|0\n", crtc_index); \
		} \
	} while (0)

#define drm_trace_tag_value(tag, value) \
	do { \
		if (g_trace_log) { \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"|%lu\n", value); \
			mtk_drm_trace_puts("C|"DRM_TRACE_ID"|"tag"|0\n"); \
		} \
	} while (0)

#define drm_trace_tag_value_byid(tag, value, id) \
	do { \
		if (g_trace_log) { \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|%lu\n", id, value); \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|0\n", id); \
		} \
	} while (0)

#define drm_trace_tag_value_state(tag, value) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"|%lu\n", value); \
	} while (0)

#define drm_trace_tag_value_state_byid(tag, value, id) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|%lu\n", id, value); \
	} while (0)

#define drm_trace_tag_value64(tag, value) \
	do { \
		if (g_trace_log) { \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"|%llu\n", value); \
			mtk_drm_trace_puts("C|"DRM_TRACE_ID"|"tag"|0\n"); \
		} \
	} while (0)

#define drm_trace_tag_value64_byid(tag, value, id) \
	do { \
		if (g_trace_log) { \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|%llu\n", id, value); \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|0\n", id); \
		} \
	} while (0)

#define drm_trace_tag_value64_state(tag, value) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"|%llu\n", value); \
	} while (0)

#define drm_trace_tag_value64_state_byid(tag, value, id) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_ID"|"tag"%d|%llu\n", id, value); \
	} while (0)

#define drm_trace_tag_name_begin(name) \
	do { \
		if (g_trace_log) \
			mtk_drm_trace_puts("B|"DRM_TRACE_ID"|"name"\n"); \
	} while (0)

#define drm_trace_tag_name_end(name) \
	do { \
		if (g_trace_log) \
			mtk_drm_trace_puts("E|"DRM_TRACE_ID"|"name"\n"); \
	} while (0)

#define drm_pkt_pool_trace_tag_value_state_byid_byclient_byuser(tag, value, id, client, user) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_PKT_POOL_ID"|"tag"%d_%d_%d|%lu\n", \
				id, client, user, value); \
	} while (0)

#define drm_msg_queue_trace_tag_value_state_byid(tag, value, id) \
	do { \
		if (g_trace_log) \
			mtk_drm_print_trace("C|"DRM_TRACE_MSG_QUEUE_ID"|"tag"%d|%lu\n", \
				id, value); \
	} while (0)

#define mtk_drm_trace_default(fmt, args...) mtk_drm_print_trace("C|"fmt"\n", ##args)

void mtk_drm_refresh_tag_start(struct mtk_ddp_comp *ddp_comp);
void mtk_drm_refresh_tag_end(struct mtk_ddp_comp *ddp_comp);
void mtk_drm_default_tag(struct mtk_ddp_comp *ddp_comp, const char *tag, enum TRACE_PATTERN pat);
void MMPathTraceDRM(struct mtk_ddp_comp *ddp_comp);
int MMPathTraceRDMA(struct mtk_ddp_comp *ddp_comp, char *str,
	unsigned int strlen, unsigned int n);
int MMPathTraceWDMA(struct mtk_ddp_comp *ddp_comp, char *str,
	unsigned int strlen, unsigned int n);
int MMPathTraceCrtcPlanes(struct drm_crtc *crtc,
	char *str, int strlen, int n);
#endif
