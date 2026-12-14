/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */
#ifndef __UX_ENGINE_THREAD_CONFIG_H
#define __UX_ENGINE_THREAD_CONFIG_H

static const char * const static_predefined_thread_names[] = {
	"nt.mm:appbrand0",
	"RenderThread",
	"JSRuntimeLooper",
	"Chrome_InProcRe",
	"Chrome_InProcGp",
	"Compositor",
	"ThreadPoolForeg",
	"VizCompositorTh"
};
#define STATIC_PREDEFINED_CNT (sizeof(static_predefined_thread_names) / sizeof(char *))

/*
 * WebView TopN predefined boost thread names (substring match)
 *
 * Empty → dynamic TOP N discovery (sort by runtime delta)
 * Non-empty → force boost these threads, skip sorting
 */
static const char * const sbe_wv_predefined_threads[] = {
	/* empty = dynamic discovery mode (default) */
};
#define SBE_WV_PREDEFINED_CNT \
	(sizeof(sbe_wv_predefined_threads) / sizeof(char *))

#endif
